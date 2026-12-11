<#
UX-007 read-only MIDI clock probe (Windows MME, no output port is ever opened, nothing is sent).
Lists every MIDI input and counts realtime bytes (F8 clock, FA start, FB continue, FC stop) for a
few seconds, so a real external clock source can be located and its tempo verified without
starting the editor. A port that another application already holds reports "busy" (the Windows
single-client limit this issue has to document).
Usage: powershell -File tools\ux007_clock_probe.ps1 [-Seconds 8] [-Port "name part"]
#>
param([int]$Seconds = 8, [string]$Port = "")
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices; using System.Collections.Generic; using System.Threading;
public class ClockProbe {
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Auto)] public struct IC { public ushort mid, pid; public uint ver; [MarshalAs(UnmanagedType.ByValTStr, SizeConst=32)] public string name; public uint sup; }
  public delegate void CB(IntPtr h, uint msg, UIntPtr inst, UIntPtr p1, UIntPtr p2);
  [DllImport("winmm.dll")] static extern uint midiInGetNumDevs();
  [DllImport("winmm.dll", CharSet=CharSet.Auto)] static extern uint midiInGetDevCaps(UIntPtr i, ref IC c, uint s);
  [DllImport("winmm.dll")] static extern uint midiInOpen(out IntPtr h, uint id, CB cb, UIntPtr inst, uint flags);
  [DllImport("winmm.dll")] static extern uint midiInStart(IntPtr h);
  [DllImport("winmm.dll")] static extern uint midiInStop(IntPtr h);
  [DllImport("winmm.dll")] static extern uint midiInClose(IntPtr h);
  class St { public long clk, fa, fb, fc, other; public List<double> t = new List<double>(); }
  public static string[] Run(string filter, int seconds) {
    var res = new List<string>(); var handles = new List<IntPtr>(); var states = new List<St>(); var names = new List<string>();
    var keep = new List<CB>();
    var sw = System.Diagnostics.Stopwatch.StartNew();
    for (uint i = 0; i < midiInGetNumDevs(); i++) {
      var c = new IC(); midiInGetDevCaps((UIntPtr)i, ref c, (uint)Marshal.SizeOf(c));
      if (filter.Length > 0 && c.name.IndexOf(filter, StringComparison.OrdinalIgnoreCase) < 0) continue;
      var st = new St();
      CB cb = (h, msg, inst, p1, p2) => { if (msg == 0x3C3) { uint d = (uint)p1.ToUInt64(); byte b = (byte)(d & 0xff);
          lock (st) { if (b == 0xF8) { st.clk++; st.t.Add(sw.Elapsed.TotalSeconds); } else if (b == 0xFA) st.fa++; else if (b == 0xFB) st.fb++; else if (b == 0xFC) st.fc++; else if (b != 0xFE) st.other++; } } };
      IntPtr hnd; uint r = midiInOpen(out hnd, i, cb, UIntPtr.Zero, 0x30000);
      if (r != 0) { res.Add(c.name + ": BUSY/NOT OPENABLE (MMRESULT " + r + ")"); continue; }
      midiInStart(hnd); keep.Add(cb); handles.Add(hnd); states.Add(st); names.Add(c.name);
    }
    Thread.Sleep(seconds * 1000);
    for (int k = 0; k < handles.Count; k++) {
      midiInStop(handles[k]); midiInClose(handles[k]);
      var st = states[k]; double bpm = 0;
      lock (st) { if (st.t.Count > 25) { double dt = st.t[st.t.Count - 1] - st.t[st.t.Count - 25]; bpm = 60.0 / dt; }
        res.Add(string.Format("{0}: F8={1} FA={2} FB={3} FC={4} other={5} tempo~{6:F1} BPM", names[k], st.clk, st.fa, st.fb, st.fc, st.other, bpm)); }
    }
    return res.ToArray();
  }
}
'@
[ClockProbe]::Run($Port, $Seconds)
