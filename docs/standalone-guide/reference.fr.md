# Roland TB-3 Standalone Editor — Guide utilisateur

Ce guide concerne l’application Standalone Editor 0.3.0 et le moteur Pattern Lab intégré bfa4897. Les essais matériels antérieurs restent liés à leurs versions et à leur configuration documentée.

## 1. Prérequis

Utilisez une Roland AIRA TB-3 (2014) et une liaison USB directe pour l’édition et la lecture matérielles. Le logiciel cible Windows 10/11 x64. Les essais matériels consignés ont utilisé Windows 10 Pro 22H2. Réglez la TB-3 sur le canal MIDI 2, fixe dans l’éditeur. Pattern Lab exige Microsoft Edge WebView2 Runtime. Aucun compilateur, compte en ligne, logiciel de musique ou Node.js n’est requis pour utiliser le paquet.

## 2. Installation et démarrage

Extrayez le paquet complet dans un dossier accessible en écriture. Conservez PatternLab/, les DLL, les licences et les sources à côté de l’exécutable. Arrêtez le séquenceur matériel, baissez le volume et fermez les autres clients MIDI. L’application s’ouvre sur Performance, avec Live-Edit désactivé et sans connexion ni envoi automatique.

## 3. Connexion à l’instrument

Dans Device, utilisez les ports d’entrée et de sortie du même appareil. Connect ouvre les ports et vérifie l’identité avant la lecture des blocs officiels. Ports open · identity pending signale une identité encore inconnue. Read all readable relit les valeurs accessibles. Receive amène le son de l’appareil dans l’éditeur sans créer de fichier ; Save ou Save As l’enregistre comme nouveau patch. Pendant une lecture ou la lecture d’un pattern, certaines commandes sont verrouillées.

## 4. En-tête, navigation et états

Les vues Performance, Sound, Effects, Library, Device et Pattern Lab sont disponibles à gauche. Panic reste accessible à tout moment. En mode Mini, la liste et les commandes globales sont abrégées. Settings ouvre les réglages. Save, Save As, Receive et le transport restent globaux. Send transfère le patch entier vers la TB-3.

| État | Sens |
|---|---|
| READ | Valeur obtenue par lecture de l’instrument. |
| VERIFIED | Valeur vérifiée par une relecture. |
| WRITTEN | Valeur envoyée. Une écriture n’équivaut pas à une relecture confirmée. |
| ASSUMED | Valeur locale ou restaurée, non corroborée par l’instrument. |
| Tiret | Valeur inconnue. Certains CC de performance n’ont aucune voie de lecture. |

Live-Edit autorise les écritures individuelles après confirmation de l’identité et fin de la lecture initiale. Un conflit signale un écart entre intention locale et valeur du périphérique. Les intentions conservées ne sont pas rejouées après reconnexion.

## 5. Réglages Performance

Cutoff, Resonance, Accent, Effect et Tuning servent à l’édition en direct. Le pavé Envelope X/Y a deux coordonnées. Modulation, Expression, Scatter et les indicateurs Pattern Slide/Accent peuvent avoir des chemins de lecture et d’écriture différents. Suivez les états et les verrous visibles. Certains contrôles restent informatifs.

## 6. Réglages Sound

Saw, Square, White Noise et Pink Noise ont chacun un interrupteur et un niveau distincts. Decay et Volume complètent les paramètres officiels. Les valeurs d’un patch et celles lues sur l’instrument peuvent diverger. Activez Live-Edit seulement pour les changements voulus sur l’appareil.

## 7. Effets

Distortion et les blocs EFX 1/2 possèdent des types et paramètres propres. Bypass masque les paramètres inutilisés. Un type inconnu laisse disponible la sélection du type. Un réglage inutilisé dans le type choisi ne produit aucun effet. Les plages détaillées sont documentées dans FEATURES.md.

## 8. Bibliothèque de patches

Save As crée une nouvelle identité de patch, indépendante du nom. Save remplace la référence explicitement confirmée et conserve l’ancienne version dans Trash. Une référence introuvable ou modifiée sur disque fait basculer vers Save As. Les opérations s’appuient sur le chemin et l’empreinte de la version. Évitez les modifications concurrentes dans d’autres outils.

Rename, Duplicate et Metadata conservent les champs JSON compatibles, les blocs bruts, la provenance et les états des valeurs. Restore remet les octets et le nom de fichier d’origine. Keep both permet de récupérer un fichier sous un autre nom si nécessaire. La corbeille n’a pas de purge automatique.

Receive reprend le son de la TB-3 comme état de travail après lecture complète des blocs officiels, sans créer d’entrée ; le nom proposé est `TB-3 Receive <date heure>`. Seul Save ou Save As crée un nouveau preset, sans jamais remplacer le preset chargé auparavant. Complete concerne les valeurs requises et connues. Un patch reçu et enregistré peut être Partial, par exemple si des CC restent inconnus. Load valide le fichier et ne reprend que les valeurs connues ; en cas de modifications non enregistrées, il demande d’abord confirmation ; avec une TB-3 confirmée, il propose de transférer le patch dans le tampon de son actif et le vérifie par relecture ; sans connexion, aucun message MIDI n’est envoyé. Les presets de même nom sont listés avec provenance, date et fin d’ID. La comparaison montre seulement les différences patch/état de travail/confiance.

## 9. Données locales et récupération

La racine par défaut est %APPDATA%\TB3Editor. Library contient les .tb3patch, Trash et working-state.tb3recovery. PatternLab contient current.tb3pattern, previous.tb3pattern et les données WebView. Le journal et le rapport de capacités sont des fichiers du mode diagnostic.

L’enregistrement automatique intervient toutes les cinq secondes et à la fermeture normale. Un arrêt brutal peut perdre les dernières modifications. Les fichiers de récupération défectueux sont mis en quarantaine en .bad. Les valeurs récupérées restent ASSUMED. Une référence absente ou remplacée conduit à Save As. Le répertoire isolé de --offline-data-dir bloque l’énumération des ports et toute émission MIDI.

Sans TB-3 connectée, l’éditeur reste silencieux. Vous pouvez gérer, modifier et créer des presets et des patterns hors ligne. Pour écouter depuis l’éditeur, il faut la TB-3. Vous pouvez aussi lire un pattern exporté en MIDI dans une DAW avec un instrument logiciel.

## 10. Couche Extended

Extended est facultatif et repose sur la rétro-ingénierie. Enable Extended Layer n’envoie rien. Extended lesen est une lecture manuelle, après arrêt du transport et confirmation de connexion. Les panneaux violets EXT concernent les valeurs de patch VCF/LFO. Seul LFO Retrigger dispose d’une écriture individuelle confirmée. Les valeurs VCF Cutoff et Resonance mémorisées diffèrent des contrôles Performance en direct. Désactiver la couche laisse les valeurs Extended du patch inactives.

## 11. Première lecture dans Pattern Lab

Choisissez un exemple, LOAD ou le contrôle SMF natif. Consultez Importannahmen et réglez BPM entre 40 et 300. Choisissez A/B dans le transport global. La lecture MIDI utilise le canal 2, les vélocités 64/127, 50 % de gate et 10 % de chevauchement en slide, sans CC#102. Un changement A/B prend effet à la limite de boucle. Le mode diagnostic exige en plus l’autorisation matérielle.

Pour le séquenceur intégré, sélectionnez le pattern sur la TB-3 et réglez MIDI Clock Source sur AUTO. Le transport envoie FA au départ, F8 à 24 impulsions par noire au tempo Pattern Lab, puis FC à l’arrêt. L’état reste non confirmé en l’absence d’acquittement. Changer de famille de source arrête la précédente. Démarrez ensuite volontairement. L’éditeur ne reprend pas la lecture après une reconnexion.

## 11.1 Liste de pas, export et import PRM

Step-Anleitung… produit uniquement le fichier Markdown à partir du A/B courant, sans sauvegarde. PRM exportieren… exige une sauvegarde complète de 64 PRM, une banque/position explicite et un nouveau dossier de sortie vide. Il valide les fichiers et leurs empreintes SHA-256 et écrit une seule cible PRM et manifest.json. L’export utilise le gabarit d’origine et conserve GATE_WIDTH, BANK, PATCH, les pas inactifs et les hauteurs latentes des silences. Une PRM exportée seule sert à la comparaison, sans restauration USB.

Ces deux procédures prennent en charge de 1 à 32 pas et les grilles normale/ternaire (4/3 pas par temps), ainsi que notes, silences, réattaques, liaisons, accents et slides, y compris en bord de boucle. Les notes pertinentes doivent être entre MIDI 12 et 96. F2 représente Slide/Tie côté source, F3 Rest et F4 Accent. Une modification de Pattern Lab en attente doit se synchroniser avant export.

L’import PRM vérifie strictement un fichier, montre ses pas et demande confirmation du côté A/B. Il préserve l’autre côté et la source de lecture. Annulation et entrées invalides laissent l’état intact. Ces trois actions sont locales et sans sortie MIDI.

## 11.2 Transfert SysEx et mémorisation guidée

Le chemin direct lit cinq blocs du tampon matériel sélectionné. Les adresses de Settings, Pitch, Slide, Gate et Accent commencent respectivement par 30 00 00, 30 00 02, 30 00 04, 30 00 06 et 30 00 08, avec 00 en fin. Ces adresses ne contiennent pas le numéro d’emplacement. Ne changez pas d’emplacement entre la lecture et l’écriture. Une confirmation distincte autorise les cinq DT1 de 196 octets au total et leur vérification immédiate.

La validation SYSEX-P6 a couvert l’emplacement 34, les cinq blocs avant et après redémarrage, la PRM finale et les 63 emplacements non ciblés. Une fois la lecture de contrôle réussie, à l’arrêt, appuyez une seule fois sur REALTIME REC jusqu’à rEC. Ne jouez rien, ne déclenchez pas le transport. Débranchez USB/MIDI et redémarrez à froid directement depuis cet état. Sélectionnez un autre emplacement, puis la cible, et vérifiez par RQ1 et une sauvegarde complète. Les significations musicales de F2 et F4 suivent le mappage R2, sans validation acoustique indépendante dans P6. Aucun nouvel essai automatique.

## 12. Import MIDI et JSON

L’éditeur et la TB-3 sont monophoniques. La polyphonie peut provenir du fichier MIDI importé. Une ligne monophonique de 16 ou 32 pas en doubles croches convient le mieux.

Le MIDI est quantifié à la double croche. Les durées deviennent des notes et liaisons. Une vélocité au moins égale au seuil (par défaut 100) devient Accent. Un chevauchement au-dessus du seuil (par défaut 2 % d’un pas) devient Slide. Les périodes répétées de 16/32 pas peuvent être réduites à une période. Microtiming, swing, vélocités exactes et gate par note ne sont pas conservés.

- **LOAD** dans la vue intégrée propose de garder la note la plus aiguë ou la plus grave par pas quand il détecte de la polyphonie. Sur un même pas avec do, mi et sol, il reste donc sol ou do. Si le clip dépasse encore 32 pas après le regroupement éventuel des répétitions, vous pouvez choisir de garder uniquement les 32 premiers.
- Le bouton natif **SMF importieren…**, au-dessus de la vue intégrée, accepte les formats MIDI 0 et 1 jusqu’à 128 Kio. L’import s’arrête s’il détecte de la polyphonie ou s’il reste plus de 32 pas. Préparez le fichier dans votre DAW ou utilisez **LOAD** pour accéder aux options de réduction.

LOAD accepte aussi .apl.json et .apl-project.json. Le projet JSON peut fournir un historique de session. Le fichier natif version 2 préserve les valeurs A/B actuelles, l’emplacement et la source choisis, BPM et les paramètres sélectionnés du générateur. La version 1 reste lisible. Historique de génération, masques et annulations manuelles ne sont pas persistants.

## 13. Generator V5

La saillance indique des notes structurellement marquées. Le générateur pondère Rhythm (0,35), Pitch (0,30), Accent (0,20) et Slide (0,15) dans D. Material-D cherche aussi les rotations et de petites transpositions. Le pourcentage de référence dépend de la médiane de 300 patterns déterministes de longueur et gamme identiques. Jugez le résultat à l’écoute.

| Zone | Fraction de référence | Usage |
|---|---|---|
| Nuance | 10–15 % | Retouche légère. |
| Variante | 25–35 % | Variation apparentée. |
| Geschwister | 45–60 % | Variante plus autonome. |
| Neuinterpretation | 70–85 % | Échange expérimental d’une couche. |
| Fremd | 95–120 % | Régénération expérimentale sous contraintes de la source. |

Le curseur couvre 5–120 %. La graine par défaut est 7, la distance par défaut 30 %. Réutilisez tous les réglages et la même version du moteur avec la même source pour reproduire une variation. Le flux aléatoire du prototype Python diffère. Les touches [ et ] font varier Seed. step-fest conserve les attributs sur les pas. 303-Liste recale les notes ordonnées sur le nouveau rythme. Nuance Explorer présente les voisins à une seule modification, classés selon D, avec filtre de couche. Le changement de couche expérimental évalue 48 candidats. Les deux modes expérimentaux ignorent les masques.

Les modifications manuelles passent par le raster ou les commandes de pas. Un allongement ajoute des silences avec la dernière hauteur latente. Les valeurs hors plage sont refusées. A alimente l’historique de génération, B a ses annulations propres. Les cellules changées sont mises en évidence et les hauteurs de A restent visibles en ombre. KEEP promeut B. Verwerfen l’écarte. Avec B sélectionné, les deux actions reviennent à A.

## 14. Exercices musicaux

Créez un fill sur les pas 13–16 avec Pitch verrouillé et Nuance. Pour changer la mélodie en gardant la pulsation, utilisez Rhythmus + Accent behalten / Pitch ersetzen. Pour reformuler un motif, utilisez Pitch behalten / Rhythmus ersetzen, ou Variante avec Pitch verrouillé si l’écart est trop grand. Pour deux sections de morceau, exportez A, notez tous les réglages, puis générez et écoutez B, validez KEEP et exportez la nouvelle A.

## 15. Export MIDI et STAN

Exportez avec SMF exportieren… depuis la source A et au tempo courant. Le profil de fichier TB-03/TB-3 est un format 0 monopiste, une boucle, 96 PPQ, canal 1, vélocités 64/127, gate à 50 % et chevauchement slide à 10 %, avec CC#102 autour des cibles slide. Pour jouer via la TB-3, routez sur le canal 2. L’export fonctionne localement et sans écriture sur le synthétiseur. Le moteur intégré n’offre pas les profils, boucles ou commandes de téléchargement de la version navigateur.

## 16. Diagnostic

--diagnostics active Inspector, MIDI Monitor, Raw expert mode, Read timeout (100–5000 ms, pas de 50 ms, 750 par défaut), export des rapports et rechargement de la vue Pattern Lab. Le journal est borné. Inspector affiche confiance, provenance, intentions en attente, référence, historique et conflits. Send my value again requiert un chemin d’écriture autorisé et Live-Edit. Test Host: Cutoff est un test de développement sans intégration STAN.

## 17. Précautions d’utilisation

Démarrez à faible volume avec le transport arrêté. Sauvegardez avant l’usage d’Extended ou un transfert direct. Gardez un seul maître MIDI Clock et arrêtez la lecture pour Receive ou Read all readable. Si des notes restent bloquées, utilisez Panic, débranchez USB et fermez l’application. Conservez le dossier de données et le diagnostic pour analyse.

## 18. Limites actuelles

La compatibilité documentée concerne l’environnement Windows et USB direct testé. Le comportement sur un système sans composants d’exécution préinstallés reste à établir. L’éditeur ne fournit pas de sauvegarde/restauration intégrale de l’appareil, sélection de pattern ou de timbre, Program Change, réinitialisation ni mise à jour de micrologiciel. Le transfert SysEx confirmé vise le tampon de pattern déjà sélectionné et suit la mémorisation guidée.

L’éditeur ne traite pas l’audio et ne contient pas de synthèse autonome dans Pattern Lab. Les patterns A/B ne suivent pas l’horloge MIDI entrante. Tirets, états de confiance et distances de variation décrivent les données disponibles, pas leur qualité musicale. Une source existante est nécessaire pour Generator V5. La validation matérielle publiée vise l’emplacement 34 et les conditions du test enregistré.

Voir [le dépannage](TROUBLESHOOTING.md) et [la référence des fonctions](FEATURES.md), en anglais et en allemand.
