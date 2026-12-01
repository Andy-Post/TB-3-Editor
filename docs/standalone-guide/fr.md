# TB-3 Standalone Editor · Guide utilisateur

## language

fr

## ui

### title

TB-3 Standalone Editor · Guide utilisateur

### sub

Version {version} · Interactif et hors ligne

### search

Rechercher dans le guide

### navigation

Procédures

### stepsHeading

Pas à pas

### visualHeading

Captures et repères

### legendClick

Les numéros des captures correspondent aux étapes.

### empty

Aucune procédure correspondante.

### noGraphic

Suivez les étapes ci-dessus.

### cropNotice

Capture originale d’une version antérieure · zone inchangée

### language

Langue

### zoom

Agrandir la capture

### close

Fermer

### details

Détails de la vue

### skip

Aller à la procédure

### pending

Une capture de la version publiée reste à prendre.

### notesHeading

Notes complémentaires

### quick

- Connexion
- Enregistrer un patch
- Ouvrir une ligne de basse
- Créer une variation
- Liste de pas
- Aide MIDI

## categories

### start

Premiers pas

### sound

Édition des sons

### library

Bibliothèque de patches

### pattern

Pattern Lab et Generator V5

### transfer

Lecture et transfert de patterns

### help

Dépannage et diagnostic

## install

### title

Installer l’éditeur et repérer les vues

### summary

Décompressez la version Windows x64 et explorez les vues avant d’utiliser la TB-3.

### steps

1. Extrayez le ZIP complet dans un dossier accessible en écriture. Gardez ensemble l’exécutable, les DLL, le dossier PatternLab, les licences et l’archive des sources.
2. Lancez TB-3 Standalone Editor.exe. Pattern Lab exige Microsoft Edge WebView2 Runtime.
3. Ouvrez les vues depuis la barre de gauche. En mode Mini, P, S, E, L, D, PL et PN désignent Performance, Sound, Effects, Library, Device, Pattern Lab et Panic.
4. Vérifiez que Live-Edit est désactivé dans l’en-tête. La connexion et la lecture sont inactives au démarrage.

### notes

- La cible est Windows 10/11 x64. L’essai matériel documenté a utilisé Windows 10 Pro 22H2. Un poste dépourvu des composants d’exécution préinstallés reste à tester.

## connect

### title

Connecter la TB-3 et lire ses valeurs

### summary

Branchez une Roland AIRA TB-3 directement en USB. La capture montre les sélecteurs de ports hors ligne.

### steps

1. Arrêtez le séquenceur matériel, baissez le volume d’écoute et fermez les autres applications MIDI. Réglez la TB-3 sur le canal 2.
2. Ouvrez Device et choisissez Refresh ports si nécessaire.
3. Choisissez les ports d’entrée et de sortie de la même TB-3.
4. Cliquez sur Connect, puis attendez le badge TB-3 et la fin de la lecture initiale.
5. Arrêtez la lecture avant Read all readable. Activez Auto reconnect au besoin. La reconnexion ne renvoie pas les anciens réglages.

## offline

### title

Préparer une session sans appareil

### summary

Utilisez Library et Pattern Lab dans un dossier isolé pour travailler sans matériel.

### steps

1. Lancez l’EXE avec --offline-data-dir suivi d’un dossier distinct et absolu entre guillemets. Les racines de lecteurs et le dossier de production par défaut sont refusés.
2. Ouvrez Library pour les patches locaux.
3. Ouvrez Pattern Lab, chargez un exemple et éditez A ou B. Ce mode bloque les ports et les sorties MIDI.

## performance

### title

Utiliser les réglages Performance

### summary

Cutoff, Resonance, Accent, Effect et Envelope X/Y permettent de façonner le son sur l’instrument.

### steps

1. Ouvrez Performance et lisez les valeurs et leurs états de confiance. Un tiret indique une valeur inconnue.
2. Activez Live-Edit après confirmation de l’identité et fin de la lecture initiale.
3. Modifiez un potentiomètre autorisé ou un axe du pavé Envelope. Tuning dispose d’une voie d’écriture. Scatter Type/Depth restent verrouillés faute de voie d’écriture confirmée.
4. Désactivez Live-Edit pour reprendre la consultation. L’envoi Send du patch entier est verrouillé.

### notes

- READ/VERIFIED indiquent des valeurs confirmées par lecture. WRITTEN signifie envoyé. ASSUMED signale une valeur locale ou récupérée. Vérifiez toute modification en attente ou tout conflit avant une nouvelle écriture.

## sound

### title

Régler les oscillateurs et l’enveloppe sonore

### summary

L’onglet Sound regroupe les paramètres officiels des oscillateurs et du son.

### steps

1. Ouvrez Sound après confirmation de la connexion.
2. Avec Live-Edit, activez les oscillateurs Saw, Square, White Noise et Pink Noise voulus et réglez leurs niveaux séparés.
3. Ajustez Decay et Volume. Vérifiez l’état de confiance affiché, puis désactivez Live-Edit.

## effects

### title

Régler la distorsion, le délai et les autres effets

### summary

Les types sélectionnés déterminent les paramètres visibles dans Distortion, EFX 1 et EFX 2.

### steps

1. Ouvrez Effects après confirmation de la connexion. Activez Live-Edit pour modifier les valeurs.
2. Choisissez le type de Distortion pour désactiver l’effet ou obtenir une saturation. Ajustez les paramètres visibles du mode choisi.
3. Choisissez EFX 1 et EFX 2 séparément, par exemple Delay et Reverb. Ajustez les paramètres nommés. Bypass masque les emplacements. Un type inconnu laisse uniquement le sélecteur de type disponible.

## extended

### title

Lire Extended Layer et modifier LFO Retrigger

### summary

Les valeurs VCF et LFO facultatives sont issues de rétro-ingénierie. Sauvegardez la TB-3 et repérez la procédure de restauration avant tout essai d’écriture.

### steps

1. Dans Sound, faites défiler jusqu’à la zone de sécurité Extended.
2. Activez Enable Extended Layer. Ce bouton seul n’envoie rien.
3. Arrêtez la lecture et choisissez Extended lesen après confirmation de la connexion. Les panneaux violets EXT affichent les valeurs mémorisées.
4. Avec Live-Edit autorisé, modifiez uniquement LFO Retrigger. VCF Cutoff/Resonance et les autres valeurs Extended sont en lecture seule.

## patch-save

### title

Enregistrer l’état de travail comme patch

### summary

Save As crée un nouveau fichier .tb3patch. Save peut remplacer la référence de travail après confirmation.

### steps

1. Choisissez Save As, nommez le patch et enregistrez une nouvelle copie.
2. Utilisez Save pour la référence de travail courante. Sélection et filtres de la liste ne changent pas cette cible.
3. Vérifiez la cible annoncée, puis validez Replace pour le patch voulu. La version précédente rejoint Trash. Si la référence manque ou a changé sur disque, l’éditeur revient à Save As.

### notes

- Les deux opérations sont locales. Complete indique que les valeurs requises sont connues. Un patch peut être Partial si des valeurs CC n’ont pas pu être lues.

## patch-receive

### title

Recevoir un patch de la TB-3

### summary

Receive lit intégralement les blocs officiels avant de créer un fichier local.

### steps

1. Connectez la TB-3, attendez la confirmation de son identité et arrêtez la lecture.
2. Cliquez sur Receive et attendez le résultat.
3. Retrouvez l’entrée créée dans Library. Une lecture incomplète, des données invalides ou un délai dépassé ne produisent aucun fichier. Un patch reçu avec succès peut être Partial.

## patch-find

### title

Trouver, comparer et charger un patch localement

### summary

Préparez un son dans l’état de travail et observez les écarts avant d’intervenir sur l’instrument.

### steps

1. Recherchez dans Library par nom, catégorie, tags ou notes.
2. Limitez au besoin la liste avec Favorites only.
3. Sélectionnez un patch et consultez les différences entre patch, Working et Trust.
4. Choisissez Load locally pour valider le patch et reprendre localement les valeurs connues. Aucun MIDI n’est envoyé. Les valeurs manquantes restent inchangées et sans référence de patch.

## patch-metadata

### title

Nommer, étiqueter et dupliquer des patches

### summary

Utilisez les métadonnées pour retrouver les patches et Duplicate pour créer une copie indépendante.

### steps

1. Sélectionnez un patch et ouvrez Metadata. Modifiez le nom, les tags séparés par des virgules, Favorite, la catégorie ou les notes, puis enregistrez.
2. Utilisez Rename pour changer uniquement le nom.
3. Choisissez Duplicate pour créer un fichier indépendant avec un nouvel identifiant et les données sonores d’origine.

## patch-restore

### title

Mettre un patch à la corbeille et le restaurer

### summary

Trash est une corbeille locale sans purge automatique. Elle conserve aussi les versions précédentes issues de Save.

### steps

1. Sélectionnez le patch, cliquez sur Trash et confirmez Move to Trash.
2. Sélectionnez une entrée de la corbeille et cliquez sur Restore.
3. En cas de conflit de nom, Keep both restaure sous un nouveau nom. Abort laisse les deux fichiers intacts.

## data-recovery

### title

Sauvegarder les patches et récupérer une session

### summary

L’éditeur enregistre l’état de travail toutes les cinq secondes et à la fermeture normale.

### steps

1. Sauvegardez les fichiers .tb3patch de %APPDATA%/TB3Editor/Library via l’Explorateur. TB3EDITOR_DATA_DIR permet de déplacer la racine des données.
2. Copiez au besoin des patches dans Library, puis changez la recherche ou le filtre, ou redémarrez.
3. Au redémarrage, contrôlez les valeurs et intentions récupérées. Elles ne sont ni confirmées ni renvoyées automatiquement.
4. Conservez les fichiers .bad pour le diagnostic. Vérifiez droits, espace disque et autres instances. PatternLab contient current.tb3pattern et previous.tb3pattern.

## first-pattern

### title

Ouvrir une première ligne de basse

### summary

Chargez une ligne existante comme source A. Vous pouvez inspecter et modifier ses pas hors ligne.

### steps

1. Ouvrez Pattern Lab et attendez la vue intégrée.
2. Choisissez Beispiele … pour un exemple fourni ou LOAD pour votre fichier.
3. Réglez BPM entre 40 et 300.
4. Examinez Pitch, Gate, Accent et Slide dans A. Utilisez le transport global pour écouter sur la TB-3.

## midi-import

### title

Importer et vérifier une ligne MIDI

### summary

Un clip monophonique de 16 ou 32 pas en doubles croches constitue un bon point de départ.

### steps

1. Réglez Accent ≥, d’abord à 100, puis choisissez SMF importieren… et un fichier .mid/.midi (format 0 ou 1, jusqu’à 128 Kio). LOAD accepte aussi MIDI.
2. Pour un clip polyphonique, choisissez explicitement la note la plus haute ou basse par pas. Au-delà de 32 pas, vous pouvez choisir explicitement les 32 premiers.
3. Consultez Importannahmen pour la quantification, les durées et liaisons, Accent, Slide, la fondamentale et les répétitions détectées.

### notes

- Le microtiming, le swing, la vélocité exacte et la durée de gate individuelle sont perdus. Les slides à hauteur identique peuvent revenir comme liaisons.

## json-import

### title

Charger un pattern ou projet JSON

### summary

Un projet JSON peut fournir un historique pour la session. Le fichier de travail natif conserve d’autres données.

### steps

1. Choisissez LOAD puis un fichier .apl.json ou .apl-project.json.
2. Vérifiez la source A et l’historique chargé avec le projet.
3. Sauvegardez current.tb3pattern au besoin. La version 2 garde A/B, l’emplacement et la source sélectionnés, le tempo et les paramètres du générateur. La version 1 reste lisible.

### notes

- Le fichier natif ne rétablit pas l’historique de génération, les masques ou les piles manuelles Undo/Redo au redémarrage.

## direct-edit

### title

Éditer A et B à la main

### summary

Façonnez une ligne pas à pas ou créez une copie candidate indépendante avec B aus A anlegen.

### steps

1. Chargez A. Éditez A directement ou choisissez B aus A anlegen.
2. Sélectionnez un pas ou cliquez dans la grille. La zone Pitch crée une note. Gate alterne Rest → Note → Tie valide → Rest. Accent et Slide ont leurs propres cellules.
3. Utilisez Pitch, l’octave, Rotate, Transpose et Last Step. La longueur va de 1 à 64. L’allongement ajoute des silences et le raccourcissement est annulable.
4. Utilisez Undo/Redo du côté choisi. Les modifications de A deviennent des nœuds d’historique. B possède sa propre pile d’annulation manuelle.

### notes

- Une liaison au premier pas ou après un silence devient un silence. Les modifications manuelles restent possibles quand des masques sont actifs.

## mutate

### title

Créer une variation avec Generator V5

### summary

MUTATE crée le candidat B à partir de A. La distance sert de repère à l’écoute.

### steps

1. Réglez Abstand entre 5 et 120 %. Commencez par Variante (25–35 %, 30 % par défaut). Utilisez Nuance (10–15 %) pour des retouches ou Geschwister (45–60 %) pour un résultat plus autonome. Entre deux zones, la plus proche s’applique.
2. Réglez Seed (7 par défaut) et la sémantique rythmique. step-fest rattache Pitch/Accent/Slide au pas. 303-Liste recale la liste ordonnée de notes sur le nouveau rythme.
3. Cliquez sur MUTATE ou appuyez sur M.
4. Examinez B, les écarts surlignés et D (Rhythm/Pitch/Accent/Slide). Material-D tient aussi compte de la rotation et d’une transposition limitée.

### notes

- 100 % correspond à la distance médiane de 300 patterns déterministes de longueur et gamme identiques. Pour reproduire le résultat, notez source, graine, distance, sémantique, échange de couche, masques et version du moteur.

## locks

### title

Limiter un fill aux quatre derniers pas

### summary

Le verrouillage de couches et le masque préservent le reste de la ligne de basse.

### steps

1. Chargez 16 pas et verrouillez Pitch avec [L] pour garder les notes. Les autres boutons [L] protègent Rhythm, Accent ou Slide.
2. Faites glisser sur les numéros 13–16.
3. Choisissez Nuance et essayez des graines avec MUTATE. Écoutez le résultat retenu et validez avec KEEP.
4. Utilisez Maske zurücksetzen pour effacer verrous et plage.

### notes

- Nuance, Variante, Geschwister et Nuance Explorer respectent le masque. Neuinterpretation et Fremd l’ignorent. Si la cible est inaccessible, l’éditeur indique la distance atteinte ou un maximum estimé.

## neighbors

### title

Trouver une petite retouche dans Nuance Explorer

### summary

Parcourez des voisins distincts et valides, chacun à une seule modification de A.

### steps

1. Ouvrez Nuance Explorer dans Pattern Lab.
2. Sélectionnez toutes les couches ou filtrez par Rhythm, Pitch, Accent ou Slide.
3. Parcourez les voisins triés par distance avec ←/→. Examinez la différence dans B avant de la valider.

## reinterpret

### title

Recomposer un groove ou reformuler un motif

### summary

Neuinterpretation (70–85 %) et Fremd (95–120 %) sont des zones expérimentales qui ignorent les verrous et masques de pas.

### steps

1. Sous Schichttausch, choisissez Rhythmus behalten / Pitch ersetzen, Pitch behalten / Rhythmus ersetzen ou Rhythmus + Accent behalten / Pitch ersetzen.
2. Essayez plusieurs graines avec MUTATE et comparez groove, accents ou phrasé avec A. Pour un résultat plus proche, essayez Variante avec Pitch verrouillé.
3. Choisissez Fremd pour régénérer toutes les couches selon la densité, le vocabulaire mélodique et l’articulation de A. Le sélecteur d’échange est sans effet ici.

## keep-history

### title

Écouter, conserver et retrouver des candidats

### summary

Vous pouvez modifier B et le jouer sur la TB-3 avant de valider KEEP.

### steps

1. Choisissez B avec A/B ou Tab dans Pattern Lab. Si A joue, le changement s’effectue à la limite de boucle.
2. Utilisez KEEP ou Entrée pour promouvoir B en source A et ajouter un nœud d’historique.
3. Vous pouvez aussi choisir Verwerfen ou Échap pour écarter B. Si B est sélectionné, KEEP ou l’abandon ramène la source à A.
4. Utilisez Undo/Redo ou un nœud d’historique pour A. B a sa propre pile manuelle. Exportez les versions utiles de A et notez les paramètres pour reproduire des sections du morceau.

## play-pattern

### title

Écouter A ou B sur la TB-3

### summary

Le transport global est disponible dans chaque onglet. Pattern Lab joue des notes MIDI, avec accent par vélocité et slide par bref chevauchement legato.

### steps

1. Connectez la TB-3, confirmez son identité et réglez le tempo dans Pattern Lab.
2. Choisissez Pattern Lab · Quelle A ou Pattern Lab · Kandidat B dans le sélecteur global. B doit exister.
3. Appuyez sur Start global ou sur Espace avec le focus dans Pattern Lab. A/B bascule à la prochaine limite de boucle.
4. Appuyez sur Stop global. Pour des notes bloquées, utilisez Panic. Arrêtez avant Receive ou Read all readable.

### notes

- En mode normal, Start autorise la session de lecture. Avec --diagnostics, il faut aussi autoriser le matériel. Changer d’onglet n’arrête pas la lecture.

## clock

### title

Démarrer le séquenceur interne de la TB-3 par MIDI Clock

### summary

L’éditeur envoie le transport et l’horloge. Sélectionnez le pattern sur la TB-3.

### steps

1. Réglez MIDI Clock Source sur AUTO et choisissez l’emplacement sur l’instrument.
2. Sélectionnez TB-3 · interner Sequencer dans le transport global. Basculer entre Pattern Lab et la TB-3 arrête la source précédente.
3. Appuyez de nouveau sur Start. L’horloge suit le tempo de Pattern Lab à 24 PPQN. L’état signale un démarrage envoyé et non confirmé.
4. Appuyez sur Stop pour arrêter transport et horloge. Panic envoie également All Sound Off.

### notes

- L’éditeur ne suit pas l’horloge entrante d’une STAN. La lecture ne démarre pas seule au lancement ou à la reconnexion.

## smf-export

### title

Exporter A en fichier MIDI pour votre STAN

### summary

L’export SMF natif rend la source A suivant le profil de fichier TB-03/TB-3, pour une piste MIDI.

### steps

1. Vérifiez A et BPM. Utilisez d’abord KEEP pour exporter B.
2. Choisissez SMF exportieren… au-dessus de la vue intégrée.
3. Enregistrez un .mid et confirmez l’écrasement seulement si voulu.
4. Importez le fichier dans la STAN et routez-le sur le canal MIDI 2 pour la TB-3.

### notes

- Le fichier contient une boucle, format 0, 96 PPQ, canal 1, vélocités 64/127, gate à 50 %, chevauchement slide à 10 % et CC#102 aux cibles slide. La lecture A/B directe utilise le canal 2 sans ce CC.

## step-guide

### title

Créer une liste de pas pour une saisie manuelle

### summary

Dans la version 0.3.0, Step-Anleitung… enregistre directement un seul fichier Markdown depuis A ou B. Aucune sauvegarde préalable n’est nécessaire.

### steps

1. Choisissez A ou B et la cible banque/emplacement dans la barre native. Ce choix est indépendant de la lecture. B doit exister.
2. Cliquez sur Step-Anleitung… et enregistrez STEP-GUIDE.md ou un nom .md de votre choix.
3. Ouvrez le fichier et vérifiez la source, la cible et les pas. Laissez les modifications en cours se synchroniser.
4. Saisissez les pas sur la TB-3 dans son mode STEP REC habituel puis vérifiez le résultat sur l’instrument.

### notes

- Sont pris en charge 1–32 pas, une grille normale ou ternaire et les hauteurs MIDI utiles de 12 à 96 (C0–C6). Liaison, hauteur, grille ou longueur invalides entraînent un refus sans résultat. Aucun MIDI n’est envoyé.

## prm-export

### title

Créer un fichier PRM de comparaison avec une sauvegarde complète

### summary

PRM exportieren… prépare l’état attendu d’un emplacement cible dans deux fichiers locaux.

### steps

1. Faites une sauvegarde USB complète de 64 fichiers PRM. Choisissez A/B dans la barre native et vérifiez banque et emplacement. Par défaut, emplacement 34, banque 5 / position 2.
2. Cliquez sur PRM exportieren…, choisissez le dossier de sauvegarde puis un nouveau dossier de sortie vide.
3. Vérifiez manifest.json et l’unique fichier cible TB3_PTN<n>.PRM. Les sommes SHA-256 couvrent toute la sauvegarde. Le gabarit cible préserve GATE_WIDTH, BANK, PATCH, pas inactifs et hauteurs latentes des silences.
4. Après la saisie manuelle, refaites une sauvegarde complète pour comparer l’attendu et le réel. Le fichier isolé ne sert pas à une restauration.

### notes

- Les limites de la liste de pas s’appliquent. Côté source F2 représente Slide/Tie, F3 Rest et F4 Accent. La sauvegarde reste intacte. Aucune restauration ni sortie MIDI.

## prm-import

### title

Importer un PRM dans A ou B

### summary

La réimportation valide un fichier et affiche les pas avant de les appliquer au côté choisi.

### steps

1. Choisissez la cible native A ou B et ouvrez un PRM avec PRM importieren….
2. Examinez l’aperçu et confirmez la cible A/B affichée si la suite de pas convient.
3. Vérifiez le pattern importé dans la grille. L’autre pattern et la source de lecture sont conservés. Une annulation ou un fichier invalide ne change rien.

## sysex-transfer

### title

Transférer un pattern directement et le mémoriser sur l’instrument

### summary

La voie SysEx confirmée opère sur le tampon du pattern sélectionné sur la TB-3. Le sélecteur de l’éditeur ne vérifie ni ne modifie cette sélection matérielle.

### steps

1. Sauvegardez vos patterns importants. Choisissez A/B et la cible dans l’éditeur, puis le même emplacement sur la TB-3. Réglez Pattern Lock sur OFF et arrêtez le séquenceur.
2. Choisissez Aktuellen Slot lesen… et vérifiez la cible et les cinq blocs lus. Ne changez plus d’emplacement.
3. Validez DT1-Schreiben bestätigen… et l’avertissement. Attendez la relecture des cinq blocs DT1 (196 octets). En cas d’écart ou d’erreur, ne renvoyez rien.
4. À l’arrêt, appuyez exactement une fois sur REALTIME REC. L’écran affiche rEC. Ne jouez aucune note, ne pressez ni PLAY/STOP ni REALTIME REC une deuxième fois.
5. Depuis rEC, débranchez USB/MIDI et redémarrez normalement à froid. Sélectionnez un autre emplacement, puis la cible. Vérifiez la persistance avec une nouvelle lecture RQ1 et une sauvegarde complète.

### notes

- La persistance et les 63 emplacements non ciblés ont été vérifiés pour l’emplacement de test 34. Les autres emplacements n’ont pas été validés individuellement. Aucun nouvel essai ni restauration automatique.

## midi-help

### title

Résoudre les problèmes de ports, de lecture et de confiance

### summary

Vérifiez d’abord la connexion physique, puis l’état de la valeur concernée.

### steps

1. Vérifiez l’alimentation, l’USB direct, les pilotes et les autres applications MIDI. Utilisez Refresh ports et choisissez la bonne paire.
2. Si l’identité reste en attente, revérifiez les ports. Avec Not a TB-3, déconnectez et choisissez la bonne paire. En cas de boucle de reconnexion, essayez sans Auto reconnect.
3. Arrêtez la lecture. Attendez la fin de la lecture initiale et des opérations actives. Relancez Read all readable après stabilisation. Certaines valeurs uniquement CC restent affichées par un tiret.
4. Pour WRITTEN, une intention en attente ou un conflit, comparez la lecture et l’intention locale dans Inspector. Ne renvoyez une valeur seule que délibérément, avec Live-Edit et identité confirmée.

## runtime-help

### title

Corriger un échec au démarrage ou un Pattern Lab vide

### summary

Vérifiez d’abord le paquet complet et l’environnement d’exécution de la vue intégrée.

### steps

1. Si une DLL manque, décompressez de nouveau l’intégralité de la version et vérifiez les fichiers fournis à côté de l’EXE.
2. Installez Microsoft Edge WebView2 Runtime si nécessaire. Si le module manque, vérifiez PatternLab/index.html et ses assets dans le dossier du paquet.
3. Si la vue reste vide, attendez son initialisation, examinez le diagnostic et le module, puis essayez le rechargement disponible avec --diagnostics. Sauvegardez les données avant toute réparation manuelle.

## play-help

### title

Vérifier le silence, les notes bloquées ou un Start désactivé

### summary

Vérifiez séparément que l’éditeur émet du MIDI et que le son de la TB-3 est audible.

### steps

1. Si Start est désactivé, vérifiez l’identité de la TB-3 et les données de la source choisie. Avec --diagnostics, vérifiez aussi l’autorisation matérielle.
2. En cas de silence, vérifiez le canal 2, la sortie audio, le volume, et MIDI Clock Source = AUTO pour le séquenceur interne. Pour B, vérifiez son existence et attendez la limite de boucle.
3. Si des notes restent bloquées, utilisez Stop puis Panic. Redémarrez volontairement après avoir vérifié stabilité et mode.
4. Pour du MIDI issu de la STAN, vérifiez le routage et le canal 2. Collectez un diagnostic si le problème persiste.

## pattern-help

### title

Isoler des échecs d’import ou de génération

### summary

Simplifiez le clip ou les contraintes du générateur et vérifiez que A constitue une source valide.

### steps

1. Si l’import échoue, vérifiez le format et la présence de notes MIDI. Exportez un clip monophonique de 16 ou 32 pas ou validez les options pour polyphonie et longueur.
2. Si MUTATE ne change rien, vérifiez A, distance, graine et verrous. Retirez un verrou ou élargissez la plage si la cible est inaccessible.
3. Une graine identique exige aussi la même source, distance, sémantique rythmique, permutation, les mêmes masques et la même version du moteur. Partez d’un pattern existant ou d’un exemple.

## diagnostics

### title

Collecter un diagnostic pour un problème reproductible

### summary

Inspector, MIDI Monitor et le rapport de capacités complètent les états affichés.

### steps

1. Lancez l’EXE avec --diagnostics et reproduisez le problème en un minimum d’étapes. La lecture matérielle demande une autorisation explicite.
2. Dans Inspector, examinez confiance, origine, valeurs en attente, référence et conflits. Dans MIDI Monitor, utilisez Raw expert mode au besoin pour les détails du protocole.
3. Export diagnostics écrit capability-report.txt et session-log.txt à la racine des données. En cas de délais répétés, vérifiez le réglage de diagnostic Read timeout.
4. Notez versions de l’application et de Windows, branchements, étapes et état. Vérifiez les données privées du journal avant de le partager.

## transfer-help

### title

Résoudre un refus de liste de pas, de PRM ou de SysEx

### summary

La ligne d’état native indique quelle opération s’est arrêtée. Gardez l’état de travail et la sauvegarde intacts le temps d’identifier la cause.

### steps

1. Vérifiez A/B et laissez les modifications Pattern Lab se synchroniser. B doit exister.
2. Pour la liste de pas et l’export PRM, vérifiez longueur (1–32), grille, liaisons et hauteurs. Un import PRM refusé préserve les deux patterns.
3. Pour l’export PRM, utilisez les 64 fichiers PRM et un nouveau dossier de sortie distinct et vide. Pour la liste de pas seule, utilisez Step-Anleitung….
4. Après une erreur SysEx, un écart de relecture ou un doute sur l’emplacement de l’instrument, ne confirmez aucune écriture et ne recommencez pas. Relevez l’état et suivez les vérifications du transfert direct.

### search

validation, sauvegarde manquante, export bloqué, erreur de transfert, emplacement cible
