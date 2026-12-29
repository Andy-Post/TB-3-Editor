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

Installez l’éditeur complet pour pouvoir passer du réglage des sons aux presets et au générateur de lignes de basse. Vous pouvez découvrir l’interface avant de brancher votre TB-3.

### steps

1. Extrayez le ZIP complet dans un dossier accessible en écriture. Gardez ensemble l’exécutable, les DLL, le dossier PatternLab, les licences et l’archive des sources.
2. Lancez TB-3 Standalone Editor.exe. Pattern Lab exige Microsoft Edge WebView2 Runtime.
3. Ouvrez les vues à gauche : Performance pour les réglages live, Sound pour le son de base, Effects pour les effets, Library pour les sons, Device pour la connexion, Pattern Lab pour les basses et Panic pour l’arrêt d’urgence. Si l’espace manque, le mode Mini affiche P, S, E, L, D, PL et PN.
4. Vérifiez que Live-Edit est désactivé dans l’en-tête. La connexion et la lecture sont inactives au démarrage.

### notes

- La cible est Windows 10/11 x64. L’essai matériel documenté a utilisé Windows 10 Pro 22H2. Un poste dépourvu des composants d’exécution préinstallés reste à tester.

## connect

### title

Connecter la TB-3 et lire ses valeurs

### summary

Pour afficher et modifier les réglages de votre TB-3 sur l’ordinateur, l’éditeur doit reconnaître le bon instrument et lire ses valeurs. Branchez la Roland AIRA TB-3 directement en USB ; la capture montre la sélection des ports sans connexion active.

### steps

1. Arrêtez le séquenceur matériel, baissez le volume d’écoute et fermez les autres applications MIDI. Réglez la TB-3 sur le canal 2.
2. Ouvrez Device et choisissez Refresh ports si nécessaire.
3. Choisissez les ports d’entrée et de sortie de la même TB-3.
4. Cliquez sur Connect. Attendez que le badge TB-3 confirme la reconnaissance du bon instrument et que la première lecture de ses réglages se termine. Vous pourrez alors modifier les réglages volontairement.
5. Arrêtez la lecture avant Read all readable. Activez Auto reconnect au besoin. La reconnexion ne renvoie pas les anciens réglages.

## offline

### title

Préparer une session sans appareil

### summary

Sans TB-3 connectée, l’éditeur autonome ne produit aucun son. Vous pouvez quand même gérer, modifier et créer des presets et des patterns hors ligne. Pour écouter depuis l’éditeur, connectez la TB-3. Vous pouvez aussi exporter un pattern en fichier MIDI et le lire dans votre DAW avec un instrument logiciel.

### steps

1. Lancez l’EXE avec --offline-data-dir suivi du chemin complet d’un dossier de données séparé, entre guillemets. Exemple dans l’invite de commandes Windows, dans le dossier du programme : "TB-3 Standalone Editor.exe" --offline-data-dir "C:/TB3-Test". Les racines de lecteurs et le dossier de données habituel sont refusés.
2. Ouvrez Library pour gérer les presets locaux. Modifiez un patch localement et créez une nouvelle version avec Save As.
3. Ouvrez Pattern Lab, chargez un exemple et modifiez A ou B ou générez des variantes. Un dossier séparé isole vos essais de votre Library habituelle. Ce mode bloque les ports et les sorties MIDI.

## performance

### title

Utiliser les réglages Performance

### summary

Façonnez le son pendant une ligne de basse : Cutoff assombrit ou éclaircit le filtre, Resonance accentue la zone autour de sa fréquence de coupure, Accent règle l’accentuation, Effect dose l’effet et Envelope X/Y façonne le son. Live-Edit permet d’entendre les modifications autorisées sur l’instrument.

### steps

1. Ouvrez Performance et lisez les valeurs et leurs états de confiance. Un tiret indique une valeur inconnue.
2. Activez Live-Edit après confirmation de l’identité et fin de la lecture initiale.
3. Modifiez un potentiomètre autorisé ou un axe du pavé Envelope et écoutez le résultat. Essayez par exemple Cutoff lentement, puis Resonance. Tuning règle l’accordage et peut être écrit ; Scatter Type/Depth restent verrouillés faute de méthode d’écriture confirmée.
4. Désactivez Live-Edit pour reprendre la consultation. Load ou Send transfèrent des patches entiers.

### notes

- Trust indique à quel point l’éditeur connaît une valeur : READ/VERIFIED confirment les valeurs lues, WRITTEN signifie seulement envoyée, ASSUMED supposée localement ou restaurée. Vérifiez les modifications en attente ou les conflits avant toute nouvelle écriture.

## sound

### title

Régler les oscillateurs et l’enveloppe sonore

### summary

Construisez votre son de basse à partir de ses sources : Saw (dent de scie) pour un son riche en harmoniques, Square (carré) pour un autre timbre, et bruit blanc ou rose pour ajouter de la texture. Decay règle la décroissance et Volume le niveau sonore.

### steps

1. Ouvrez Sound après confirmation de la connexion.
2. Avec Live-Edit activé, allumez les sources Saw, Square, White Noise et Pink Noise voulues avec leurs interrupteurs. Réglez séparément leurs niveaux : essayez d’abord Saw seul, puis ajoutez un peu de bruit.
3. Ajustez Decay et Volume. Vérifiez l’état de confiance affiché, puis désactivez Live-Edit.

## effects

### title

Régler la distorsion, le délai et les autres effets

### summary

Donnez du caractère ou de l’espace à la basse : Distortion rend le son plus rugueux, Delay crée des répétitions et Reverb une impression d’espace. Choisissez d’abord le type d’effet ; l’éditeur affiche ensuite les réglages correspondants.

### steps

1. Ouvrez Effects après confirmation de la connexion. Activez Live-Edit pour modifier les valeurs.
2. Choisissez le type de Distortion : Bypass désactive l’effet, Overdrive/Distortion rend la basse plus rugueuse. Ajustez les réglages visibles et comparez le son avec et sans effet.
3. Choisissez EFX 1 et EFX 2 séparément, par exemple Delay et Reverb. Ajustez les paramètres nommés. Bypass masque les emplacements. Un type inconnu laisse uniquement le sélecteur de type disponible.

## extended

### title

Lire Extended Layer et modifier LFO Retrigger

### summary

Extended Layer affiche des réglages supplémentaires du filtre (VCF) et de modulation (LFO). Ils proviennent de l’analyse de l’instrument et ne sont pas tous validés en écriture. Sauvegardez la TB-3 et repérez la procédure de restauration avant tout essai d’écriture.

### steps

1. Dans Sound, faites défiler jusqu’à la zone de sécurité Extended.
2. Activez Enable Extended Layer. Ce bouton seul n’envoie rien.
3. Arrêtez la lecture et choisissez Extended lesen après confirmation de la connexion. Les panneaux violets EXT affichent les valeurs mémorisées.
4. Avec Live-Edit autorisé, modifiez uniquement LFO Retrigger. Ce réglage concerne le redémarrage de la modulation lors d’une note. VCF Cutoff/Resonance et toutes les autres valeurs Extended sont en lecture seule.

## patch-save

### title

Enregistrer l’état de travail comme patch

### summary

Enregistrez un son réussi sous forme de patch, c’est-à-dire de preset sonore sur l’ordinateur. Save As crée un nouveau fichier .tb3patch pour une variante ; Save actualise le patch chargé après confirmation.

### steps

1. Choisissez Save As, nommez le patch et enregistrez une nouvelle copie.
2. Utilisez Save pour actualiser le patch actuellement chargé. Sélectionner une autre entrée ou modifier un filtre ne change pas cette destination.
3. Vérifiez la cible annoncée, puis validez Replace pour le patch voulu. La version précédente rejoint Trash. Si la référence manque ou a changé sur disque, l’éditeur revient à Save As.

### notes

- Les deux actions enregistrent uniquement sur l’ordinateur. Complete signifie que les valeurs requises sont connues. Partial signifie que certaines valeurs peuvent manquer, par exemple si elles sont uniquement accessibles par messages MIDI Control Change (CC).

## patch-receive

### title

Recevoir un patch de la TB-3

### summary

Si le son actuel de votre TB-3 vous plaît, utilisez Receive pour l’amener dans l’éditeur. Receive lit les blocs officiels et reprend les réglages lisibles comme état de travail, sans encore créer de fichier. Le nom du patch propose `TB-3 Receive <date heure>`, jamais le nom d’un preset chargé auparavant. Seul Save ou Save As enregistre le son comme nouveau preset ; un preset chargé auparavant n’est pas écrasé.

### steps

1. Connectez la TB-3, attendez la confirmation de son identité et arrêtez la lecture.
2. Cliquez sur Receive pour récupérer les réglages sonores de la TB-3 sur l’ordinateur. En cas de modifications locales non enregistrées, l’éditeur demande d’abord confirmation ; les changements faits sur l’appareil lui-même sont repris sans question. Attendez le message de fin `Receive OK … im Editor, noch nicht gespeichert`.
3. Cliquez sur Save ou Save As pour enregistrer le son comme nouveau preset dans Library. D’ici là, le point de modification signale des changements non enregistrés et Load demande confirmation avant de les remplacer. Un patch reçu et enregistré peut être Partial.

## patch-find

### title

Trouver, comparer et charger un patch

### summary

Retrouvez par exemple votre son de basse préféré, comparez-le aux réglages affichés et chargez-le avec Load. Load fait du patch l’état de travail (état visé). Avec une TB-3 connectée, Load demande s’il faut transférer le patch. Sans transfert, le son de l’instrument reste inchangé et la ligne d’état indique `TB-3 unverändert`.

### steps

1. Recherchez dans Library par nom, catégorie, tags ou notes.
2. Limitez au besoin la liste avec Favorites only.
3. Sélectionnez un patch. La comparaison affiche uniquement les écarts : Patch est le réglage enregistré, Working la valeur actuelle dans l’éditeur et Trust son état de confirmation. Repérez par exemple une valeur Cutoff différente.
4. Choisissez Load pour valider le patch et reprendre les valeurs connues. Les valeurs manquantes restent inchangées et sans référence de patch. En cas de modifications non enregistrées, Load demande d’abord confirmation ; Annuler ne change rien. Avec une TB-3 confirmée, Load demande s’il faut transférer le patch vers la TB-3, puis le vérifie par relecture. Sans connexion, aucun MIDI n’est envoyé.

## patch-metadata

### title

Nommer, étiqueter et dupliquer des patches

### summary

Donnez aux sons des noms et mots-clés faciles à retenir, par exemple Acid, doux ou live. Vous les retrouverez rapidement ; Duplicate crée une copie indépendante pour une nouvelle idée sonore.

### steps

1. Sélectionnez un patch et ouvrez Metadata (informations sur le son). Donnez-lui un nom, des tags séparés par des virgules, marquez-le comme Favorite, choisissez une catégorie ou ajoutez des Notes, par exemple le morceau auquel il est destiné. Enregistrez.
2. Utilisez Rename pour changer uniquement le nom.
3. Choisissez Duplicate pour créer un fichier indépendant avec un nouvel identifiant et les données sonores d’origine.

## patch-restore

### title

Mettre un patch à la corbeille et le restaurer

### summary

Rangez votre liste de presets sans perdre définitivement un son. Trash déplace les fichiers locaux dans une corbeille qui ne se vide pas automatiquement. Les anciennes versions issues de Save s’y trouvent aussi.

### steps

1. Sélectionnez le patch, cliquez sur Trash et confirmez Move to Trash.
2. Sélectionnez une entrée de la corbeille et cliquez sur Restore.
3. Si le nom du fichier d’origine est déjà utilisé, choisissez Keep both pour garder les deux versions sous des noms distincts. Abort annule et laisse les deux fichiers intacts.

## data-recovery

### title

Sauvegarder les patches et récupérer une session

### summary

Protégez vos sons et lignes de basse contre la perte de données. L’éditeur enregistre son état de travail toutes les cinq secondes et à la fermeture normale ; une copie séparée des fichiers vous protège aussi en cas de panne de l’ordinateur.

### steps

1. Sauvegardez les fichiers .tb3patch de %APPDATA%/TB3Editor/Library via l’Explorateur. TB3EDITOR_DATA_DIR permet de déplacer la racine des données.
2. Copiez au besoin des patches dans Library, puis changez la recherche ou le filtre, ou redémarrez.
3. Après redémarrage, vérifiez les valeurs et modifications prévues qui ont été récupérées. Elles reflètent le dernier état de travail, pas forcément le son matériel actuel. Elles ne sont ni confirmées ni renvoyées automatiquement.
4. Conservez les fichiers .bad pour le diagnostic. Vérifiez droits, espace disque et autres instances. PatternLab contient current.tb3pattern et previous.tb3pattern.

## first-pattern

### title

Ouvrir une première ligne de basse

### summary

Partez d’une idée musicale plutôt que d’une grille vide. La source A est votre ligne de basse de départ ; ses pas sont les positions du motif de notes répété. Vous pouvez la consulter et la modifier sans la TB-3.

### steps

1. Ouvrez Pattern Lab et attendez la vue intégrée.
2. Choisissez Beispiele … pour un exemple fourni ou LOAD pour votre fichier.
3. Réglez BPM entre 40 et 300.
4. Lisez la grille de A : Pitch indique la hauteur, Gate distingue note, silence (Rest) et note tenue (Tie). Accent souligne une note et Slide crée des transitions glissées. Écoutez le pattern sur la TB-3 avec le transport global.

## midi-import

### title

Importer et vérifier une ligne MIDI

### summary

Utilisez une ligne de basse de votre DAW (logiciel de musique) comme point de départ du générateur. L’éditeur et la TB-3 sont monophoniques et utilisent une seule note à la fois. Ici, la polyphonie concerne uniquement le fichier MIDI importé. Un clip monophonique de 16 ou 32 pas en doubles croches convient le mieux.

### steps

1. Réglez d’abord Accent ≥ sur 100. Les notes à partir de cette vélocité MIDI deviennent accentuées. Pour un clip compatible, choisissez SMF importieren… au-dessus de la vue intégrée et ouvrez un fichier .mid/.midi (format 0 ou 1, jusqu’à 128 Kio). L’import natif s’arrête s’il détecte de la polyphonie ou si le clip dépasse encore 32 pas après le regroupement éventuel des répétitions.
2. Utilisez LOAD dans la vue intégrée pour ne garder qu’une note par pas ou raccourcir un clip trop long. Si do, mi et sol sonnent ensemble sur le même pas, l’option de la note la plus aiguë garde uniquement sol, et celle de la note la plus grave garde uniquement do. S’il reste plus de 32 pas après le regroupement des répétitions, vous pouvez choisir d’importer uniquement les 32 premiers.
3. Consultez Importannahmen : comment les notes ont été alignées sur la grille (quantification), comment les notes tenues (ties), accents et slides ont été interprétés, et quelle fondamentale et répétition ont été détectées. Vérifiez que le résultat correspond à votre ligne.

### notes

- Le microtiming, le swing, la vélocité exacte et la durée de gate individuelle sont perdus. Les slides à hauteur identique peuvent revenir comme liaisons.

## json-import

### title

Charger un pattern ou projet JSON

### summary

Ouvrez une ligne de basse ou un projet du générateur enregistré auparavant. JSON est simplement un format de fichier ; un projet peut contenir des variantes antérieures pour cette session. Le fichier de travail automatique conserve d’autres informations.

### steps

1. Choisissez LOAD puis un fichier .apl.json ou .apl-project.json.
2. Vérifiez la source A dans la grille. Si vous avez ouvert un projet, des versions antérieures peuvent aussi être disponibles dans l’historique.
3. Pour un fichier nommé, choisissez sa cible dans le champ A/B natif et utilisez Pattern Save As… ou Pattern Load…. Save met à jour le fichier associé après confirmation ; Load ne remplace un pattern occupé qu’après confirmation et laisse l’autre pattern, la lecture et le contexte KEEP inchangés. Ces actions locales n’envoient aucun MIDI/SysEx. Sauvegardez séparément current.tb3pattern au besoin. La version 2 garde A/B, l’emplacement et la source sélectionnés, le tempo et les paramètres du générateur. La version 1 reste lisible. Les fichiers .tb3pattern nommés sont distincts de cette récupération, des presets de son, de SMF/PRM et du transfert matériel.

### notes

- Le fichier natif ne rétablit pas l’historique de génération, les masques ou les piles manuelles Undo/Redo au redémarrage.

## direct-edit

### title

Éditer A et B à la main

### summary

Travaillez les hauteurs, silences, notes liées, accents et glissements comme sur un séquenceur pas à pas. A est votre motif de départ ; B aus A anlegen crée une deuxième version pour expérimenter sans modifier A.

### steps

1. Chargez A. Éditez A directement ou choisissez B aus A anlegen.
2. Sélectionnez un pas ou cliquez dans la grille. Pitch place une note à la hauteur voulue. Gate alterne silence (Rest), nouvelle note et note tenue valide (Tie), puis revient au silence. Accent souligne et Slide fait glisser les notes ; chacun a ses propres cellules.
3. Pitch et l’octave changent la hauteur ; Rotate décale le motif de façon circulaire dans la grille, Transpose déplace toute la ligne vers l’aigu ou le grave. Last Step fixe la longueur (1–64). Allonger ajoute des silences ; raccourcir est annulable.
4. Utilisez Undo/Redo du côté choisi. Les modifications de A deviennent des nœuds d’historique. B possède sa propre pile d’annulation manuelle.

### notes

- Une liaison au premier pas ou après un silence devient un silence. Les modifications manuelles restent possibles quand des masques sont actifs.

## mutate

### title

Créer une variation avec Generator V5

### summary

Demandez au générateur une nouvelle version B de la ligne A, par exemple pour la deuxième partie d’un morceau. La distance indique à quel point B doit approximativement différer de A ; Seed donne des propositions différentes avec les mêmes réglages. A reste intacte tant que vous n’adoptez pas B.

### steps

1. Réglez Abstand (5–120 %) : à quel point la nouvelle ligne doit-elle différer de l’originale ? Commencez par Variante (25–35 %, 30 % par défaut) pour une réponse reconnaissable à A. Nuance (10–15 %) convient à un petit fill, Geschwister (45–60 %) à une ligne plus indépendante. Entre les plages, la méthode la plus proche s’applique.
2. Seed (7 par défaut) est le nombre de départ qui guide le choix des modifications, pas un réglage sonore : passez seulement de 7 à 8 pour chercher une autre idée à distance égale. La sémantique rythmique détermine ce que deviennent notes, accents et slides quand le rythme change : step-fest les garde à leurs pas (p. ex. Do au pas 1) ; 303-Liste conserve leur ordre et les répartit sur le nouveau rythme (p. ex. Do–Sol–Do reste un motif mélodique).
3. Cliquez sur MUTATE ou appuyez sur M. La proposition apparaît dans B ; A reste disponible pour la comparaison. Essayez un autre Seed si nécessaire sans changer la distance.
4. Examinez les modifications surlignées dans B et écoutez A et B. D indique la distance globale mesurée ; les barres Rhythm/Pitch/Accent/Slide montrent quelles propriétés musicales diffèrent. Material-D tient aussi compte du décalage circulaire et d’une transposition limitée pour reconnaître des motifs similaires. Les chiffres ne jugent pas la qualité musicale.

### notes

- 100 % ne signifie pas que toutes les notes changent. La référence est la distance médiane à 300 patterns aléatoires générés de façon reproductible, de même longueur et gamme. Avec la même version du générateur, la même source, le même Seed et les mêmes réglages donnent le même résultat. Notez source, Seed, distance, sémantique rythmique, échange de couches, masques et version du moteur.

## locks

### title

Limiter un fill aux quatre derniers pas

### summary

Créez un petit fill à la fin de la mesure sans reconstruire le motif principal. Les Layer Locks protègent des propriétés musicales comme la hauteur ; le masque de pas sélectionne les positions où le générateur peut tenter des modifications.

### steps

1. Chargez 16 pas. Cliquez sur [L] à côté de Pitch si le générateur ne doit pas changer les hauteurs. [L] à côté de Rhythm protège le motif notes/silences, Accent les accents, Slide les transitions glissées. Verrouillez seulement ce qui doit rester identique musicalement.
2. Faites glisser sur les numéros 13–16 pour limiter les modifications autorisées à la fin de la mesure. Le début de la ligne reste ainsi intact.
3. Choisissez Nuance et essayez différents nombres Seed avec MUTATE. Cherchez un fill qui ramène naturellement au début. Écoutez la meilleure version et adoptez-la avec KEEP.
4. Utilisez Maske zurücksetzen pour effacer verrous et plage.

### notes

- Nuance, Variante, Geschwister et Nuance Explorer respectent verrous et plage de pas ; vous pouvez toujours modifier les pas à la main. Attention : Neuinterpretation et Fremd ignorent le masque. Si la distance souhaitée est impossible avec les verrous, l’éditeur indique la distance atteinte ou un maximum estimé.

## neighbors

### title

Trouver une petite retouche dans Nuance Explorer

### summary

Si une ligne de basse vous plaît presque, recherchez une petite modification ciblée plutôt qu’une nouvelle version complète. Nuance Explorer parcourt des variantes valides et distinctes, à exactement une modification de A, par exemple un accent modifié.

### steps

1. Ouvrez Nuance Explorer dans Pattern Lab.
2. Parcourez toutes les couches ou filtrez précisément : choisissez Accent si vous voulez seulement modifier une accentuation, ou Pitch pour une autre hauteur. Rhythm concerne notes/silences, Slide les transitions glissées.
3. Parcourez les voisins triés par distance avec ←/→. Examinez la différence dans B avant de la valider.

## reinterpret

### title

Recomposer un groove ou reformuler un motif

### summary

Inventez une nouvelle ligne sur le groove d’origine ou changez le phrasé d’un motif. Neuinterpretation (70–85 %) et Fremd (95–120 %) sont des plages expérimentales pour de grands changements ; toutes deux ignorent les Layer Locks et les masques de pas.

### steps

1. Choisissez Schichttausch selon votre objectif musical : Rhythmus behalten / Pitch ersetzen garde le groove avec de nouvelles notes ; Pitch behalten / Rhythmus ersetzen donne un nouveau phrasé au motif ; Rhythmus + Accent behalten / Pitch ersetzen crée de nouvelles notes en gardant groove et accents.
2. Essayez plusieurs valeurs de Seed avec MUTATE et comparez groove, accents ou phrasé avec A. Pour un résultat plus proche, essayez Variante avec Pitch verrouillé.
3. Choisissez Fremd pour régénérer toutes les couches selon la densité, le vocabulaire mélodique et l’articulation de A. Le sélecteur d’échange est sans effet ici.

## keep-history

### title

Écouter, conserver et retrouver des candidats

### summary

Comparez la ligne d’origine A à la proposition B, modifiez B si nécessaire et écoutez les deux. KEEP fait d’une idée réussie le nouveau point de départ ; l’historique permet de retrouver des versions antérieures de A.

### steps

1. Choisissez B avec A/B ou Tab dans Pattern Lab. Si A joue, le changement s’effectue à la limite de boucle.
2. Choisissez KEEP ou Entrée seulement lorsque B vous plaît musicalement. B devient le nouveau A, apparaît dans l’historique et sert de point de départ à la prochaine proposition MUTATE.
3. Vous pouvez aussi choisir Verwerfen ou Échap pour écarter B. Si B est sélectionné, KEEP ou l’abandon ramène la source à A.
4. Utilisez Undo/Redo ou un nœud d’historique pour A. B a sa propre pile manuelle. Exportez les versions utiles de A et notez les paramètres pour reproduire des sections du morceau.

## play-pattern

### title

Écouter A ou B sur la TB-3

### summary

Écoutez votre ligne de basse avec le véritable son de la TB-3 avant de choisir une variante. Le transport commun (Start/Stop) est disponible dans chaque onglet. Pattern Lab envoie les notes MIDI, les accents par vélocité et les slides par un bref chevauchement de notes.

### steps

1. Connectez la TB-3, confirmez son identité et réglez le tempo dans Pattern Lab.
2. Choisissez Pattern Lab · Quelle A ou Pattern Lab · Kandidat B dans le sélecteur global. B doit exister.
3. Appuyez sur Start global ou sur Espace quand Pattern Lab a le focus. En comparant A et B, la nouvelle version démarre au début de la boucle suivante au lieu de sauter au milieu du motif.
4. Appuyez sur Stop global. Pour des notes bloquées, utilisez Panic. Arrêtez avant Receive ou Read all readable.

### notes

- En mode normal, Start autorise la session de lecture. Avec --diagnostics, il faut aussi autoriser le matériel. Changer d’onglet n’arrête pas la lecture.

## clock

### title

Démarrer le séquenceur interne de la TB-3 par MIDI Clock

### summary

Faites jouer les patterns enregistrés dans la TB-3 au tempo de l’éditeur. MIDI Clock fournit la pulsation commune ; l’éditeur envoie le rythme d’horloge et Start/Stop, mais vous choisissez le pattern sur l’instrument.

### steps

1. Réglez MIDI Clock Source sur AUTO et choisissez l’emplacement sur l’instrument.
2. Sélectionnez TB-3 · interner Sequencer dans le transport global. Basculer entre Pattern Lab et la TB-3 arrête la source précédente.
3. Appuyez volontairement de nouveau sur Start. L’horloge transmet à la TB-3 le tempo de Pattern Lab (24 impulsions MIDI par noire, 24 PPQN). L’état indique un démarrage envoyé mais non confirmé : vérifiez que l’instrument joue effectivement.
4. Appuyez sur Stop pour arrêter transport et horloge. Panic envoie également All Sound Off.

### notes

- L’éditeur ne suit pas l’horloge entrante d’une STAN. La lecture ne démarre pas seule au lancement ou à la reconnexion.

## smf-export

### title

Exporter A en fichier MIDI pour votre STAN

### summary

Emportez une ligne réussie dans votre DAW sous forme de clip MIDI pour l’arranger. SMF (Standard MIDI File) contient des notes et informations de jeu, pas de l’audio ; l’export utilise le profil de fichier TB-03/TB-3 pour la source A.

### steps

1. Vérifiez A et BPM. Utilisez d’abord KEEP pour exporter B.
2. Choisissez SMF exportieren… au-dessus de la vue intégrée.
3. Enregistrez un .mid et confirmez l’écrasement seulement si voulu.
4. Importez le fichier .mid dans une piste MIDI de votre DAW et réglez sa sortie vers la TB-3 sur le canal MIDI 2. Vous pouvez alors modifier les notes dans l’arrangement et jouer le son sur l’instrument.

### notes

- Le fichier contient une boucle, format 0, 96 PPQ, canal 1, vélocités 64/127, gate à 50 %, chevauchement slide à 10 % et CC#102 aux cibles slide. La lecture A/B directe utilise le canal 2 sans ce CC.

## step-guide

### title

Créer une liste de pas pour une saisie manuelle

### summary

Si vous préférez programmer sur l’instrument, Step-Anleitung… dans la version 0.3.0 crée une liste lisible des notes, silences et articulations à saisir depuis A ou B. Aucun backup n’est nécessaire pour créer ce fichier ; il ne modifie pas la TB-3.

### steps

1. Choisissez A ou B et la cible banque/emplacement dans la barre native. Ce choix est indépendant de la lecture. B doit exister.
2. Cliquez sur Step-Anleitung… et enregistrez STEP-GUIDE.md ou un nom .md de votre choix.
3. Ouvrez le fichier dans un éditeur de texte. Vérifiez A/B, banque/emplacement et l’ordre des pas à saisir. Attendez d’abord la synchronisation des modifications Pattern Lab en cours avec l’éditeur principal.
4. Saisissez les pas sur la TB-3 dans son mode STEP REC habituel puis vérifiez le résultat sur l’instrument.

### notes

- Sont pris en charge 1–32 pas, une grille normale ou ternaire et les hauteurs MIDI utiles de 12 à 96 (C0–C6). Liaison, hauteur, grille ou longueur invalides entraînent un refus sans résultat. Aucun MIDI n’est envoyé.

## prm-export

### title

Créer un fichier PRM de comparaison avec une sauvegarde complète

### summary

Après la saisie manuelle, vérifiez si le pattern enregistré dans la TB-3 correspond à votre création. PRM est le format de pattern de la TB-3 ; PRM exportieren… crée localement un fichier cible attendu et un manifeste de vérification, pas un fichier à restaurer directement sur l’instrument.

### steps

1. Faites une sauvegarde USB complète de 64 fichiers PRM. Choisissez A/B dans la barre native et vérifiez banque et emplacement. Par défaut, emplacement 34, banque 5 / position 2.
2. Cliquez sur PRM exportieren…, choisissez le dossier de sauvegarde puis un nouveau dossier de sortie vide.
3. Vérifiez manifest.json (rapport de vérification) et l’unique fichier cible TB3_PTN<n>.PRM. Les empreintes numériques SHA-256 couvrent toute la sauvegarde. Le gabarit préserve GATE_WIDTH, BANK, PATCH, les pas inactifs et les hauteurs mémorisées des silences.
4. Après la saisie manuelle, refaites une sauvegarde complète pour comparer l’attendu et le réel. Le fichier isolé ne sert pas à une restauration.

### notes

- Les limites de la liste de pas s’appliquent. Côté source F2 représente Slide/Tie, F3 Rest et F4 Accent. La sauvegarde reste intacte. Aucune restauration ni sortie MIDI.

## prm-import

### title

Importer un PRM dans A ou B

### summary

Récupérez un pattern TB-3 enregistré dans un fichier PRM dans le générateur, par exemple pour créer des variantes d’un motif préféré. Vous visualisez les pas avant de modifier A ou B.

### steps

1. Choisissez la cible native A ou B et ouvrez un PRM avec PRM importieren….
2. Lisez l’aperçu des notes et articulations, par exemple Accent et Slide. Confirmez la cible A/B affichée seulement si vous voulez y appliquer cette suite de pas.
3. Vérifiez le pattern importé dans la grille. L’autre pattern et la source de lecture sont conservés. Une annulation ou un fichier invalide ne change rien.

## sysex-transfer

### title

Transférer un pattern directement et le mémoriser sur l’instrument

### summary

Transférez un pattern directement vers la TB-3 au lieu de saisir les pas à la main. SysEx transporte des données propres à l’instrument via MIDI. La méthode confirmée modifie le tampon d’édition du pattern actuellement sélectionné ; l’éditeur ne peut ni vérifier ni changer cette sélection. Suivez toutes les étapes pour enregistrer en sécurité.

### steps

1. Sauvegardez vos patterns importants. Choisissez A/B et la cible dans l’éditeur, puis le même emplacement sur la TB-3. Réglez Pattern Lock sur OFF et arrêtez le séquenceur.
2. Choisissez Aktuellen Slot lesen… et vérifiez la cible et les cinq blocs lus. L’éditeur a besoin des données actuelles comme base sûre avant d’écrire. Ne changez plus d’emplacement.
3. Validez DT1-Schreiben bestätigen… et l’avertissement. Les cinq blocs DT1 (196 octets chacun) sont écrits dans le tampon du pattern. Attendez que l’éditeur relise et compare les cinq (Live-Read-back). En cas d’écart ou d’erreur, ne renvoyez rien.
4. À l’arrêt, appuyez exactement une fois sur REALTIME REC. L’écran affiche rEC. Ne jouez aucune note, ne pressez ni PLAY/STOP ni REALTIME REC une deuxième fois.
5. Depuis rEC, débranchez USB/MIDI et éteignez puis rallumez normalement la TB-3 (redémarrage à froid). Sélectionnez un autre emplacement, puis la cible. Relisez la cible via RQ1 et créez une sauvegarde USB complète pour vérifier que le pattern est enregistré durablement.

### notes

- La persistance et les 63 emplacements non ciblés ont été vérifiés pour l’emplacement de test 34. Les autres emplacements n’ont pas été validés individuellement. Aucun nouvel essai ni restauration automatique.

## midi-help

### title

Résoudre les problèmes de ports, de lecture et de confiance

### summary

Si des valeurs manquent ou si la connexion échoue, commencez par le câble et les ports MIDI. Trust indique ensuite la fiabilité d’une valeur affichée : lue sur l’instrument, seulement envoyée ou supposée localement.

### steps

1. Vérifiez l’alimentation, l’USB direct, les pilotes et les autres applications MIDI. Utilisez Refresh ports et choisissez la bonne paire.
2. Si l’identité reste en attente, revérifiez les ports. Avec Not a TB-3, déconnectez et choisissez la bonne paire. En cas de boucle de reconnexion, essayez sans Auto reconnect.
3. Arrêtez la lecture. Attendez la fin de la lecture initiale et des opérations actives. Relancez Read all readable après stabilisation. Certaines valeurs uniquement CC restent affichées par un tiret.
4. Pour WRITTEN (envoyé), Pending (en attente) ou un conflit, vérifiez dans Inspector si la valeur lue sur l’instrument correspond au réglage souhaité. Ne renvoyez une seule valeur que volontairement, avec Live-Edit et identité confirmée.

## runtime-help

### title

Corriger un échec au démarrage ou un Pattern Lab vide

### summary

Si le programme ne démarre pas ou si la grille de basse reste vide, vérifiez d’abord les fichiers fournis et le composant Windows qui affiche Pattern Lab. Vous évitez ainsi de modifier inutilement vos sons ou patterns.

### steps

1. Si une DLL manque, décompressez de nouveau l’intégralité de la version et vérifiez les fichiers fournis à côté de l’EXE.
2. Installez Microsoft Edge WebView2 Runtime si nécessaire : ce composant Windows affiche Pattern Lab dans l’éditeur. Si les fichiers de Pattern Lab manquent, vérifiez PatternLab/index.html et ses assets dans le dossier du paquet.
3. Si la vue reste vide, attendez son initialisation, examinez le diagnostic et le module, puis essayez le rechargement disponible avec --diagnostics. Sauvegardez les données avant toute réparation manuelle.

## play-help

### title

Vérifier le silence, les notes bloquées ou un Start désactivé

### summary

Le silence ne signifie pas forcément que la ligne est incorrecte : MIDI transmet des instructions de jeu, pas de son audible. Vérifiez séparément la lecture de l’éditeur, les réglages de l’instrument et sa sortie audio.

### steps

1. Si Start est désactivé, vérifiez l’identité de la TB-3 et les données de la source choisie. Avec --diagnostics, vérifiez aussi l’autorisation matérielle.
2. En cas de silence, vérifiez le canal 2, la sortie audio, le volume, et MIDI Clock Source = AUTO pour le séquenceur interne. Pour B, vérifiez son existence et attendez la limite de boucle.
3. Si une note ne s’arrête pas, appuyez sur Stop puis Panic pour couper les notes bloquées. Redémarrez volontairement lorsque l’instrument est stable et le bon mode de lecture sélectionné.
4. Pour du MIDI issu de la STAN, vérifiez le routage et le canal 2. Collectez un diagnostic si le problème persiste.

## pattern-help

### title

Isoler des échecs d’import ou de génération

### summary

Si l’import échoue ou si le générateur modifie à peine le motif, partez d’un pattern A simple et valide. Trop de propriétés verrouillées ou trop peu de pas modifiables peuvent empêcher d’atteindre la variation souhaitée.

### steps

1. Si l’import échoue, vérifiez le format et la présence de notes MIDI. Pour SMF importieren…, préparez un clip monophonique de 16 ou 32 pas dans votre DAW. Avec LOAD, utilisez les options proposées pour résoudre la polyphonie détectée ou raccourcir le clip.
2. Si MUTATE ne change rien, vérifiez A, distance, Seed et verrous. Si Pitch, Rhythm, Accent et Slide sont tous verrouillés, par exemple, le générateur n’a aucune marge. Retirez un verrou ou élargissez la plage si la distance cible est inaccessible.
3. Un Seed identique exige aussi la même source, distance, sémantique rythmique, permutation, les mêmes masques et la même version du moteur. Partez d’un pattern existant ou d’un exemple.

## diagnostics

### title

Collecter un diagnostic pour un problème reproductible

### summary

Si un problème se reproduit, rassemblez des informations pour le diagnostic plutôt que de modifier des réglages au hasard. Inspector indique la provenance des valeurs, MIDI Monitor les messages transmis et le rapport de capacités les fonctions disponibles.

### steps

1. Lancez l’EXE avec --diagnostics et reproduisez le problème en un minimum d’étapes. La lecture matérielle demande une autorisation explicite.
2. Dans Inspector, examinez confiance, origine, valeurs en attente, référence et conflits. Dans MIDI Monitor, utilisez Raw expert mode au besoin pour les détails du protocole.
3. Choisissez Export diagnostics pour enregistrer capability-report.txt et session-log.txt dans le dossier de données de l’application. La boîte de dialogue affiche le dossier complet ; Pfad kopieren (copier le chemin) ou Ordner öffnen (ouvrir le dossier) mène directement aux fichiers. Le support pourra comprendre les fonctions disponibles et le déroulement. En cas de délais dépassés répétés, le réglage de diagnostic Read timeout peut être pertinent.
4. Notez versions de l’application et de Windows, branchements, étapes et état. Vérifiez les données privées du journal avant de le partager.

## transfer-help

### title

Résoudre un refus de liste de pas, de PRM ou de SysEx

### summary

Si la création de la liste de pas, la comparaison PRM ou le transfert direct est refusé, la ligne d’état indique quelle opération s’est arrêtée. Ne modifiez ni l’état de travail ni la sauvegarde avant d’en comprendre la cause.

### steps

1. Vérifiez A/B et laissez les modifications Pattern Lab se synchroniser. B doit exister.
2. Pour la liste de pas et l’export PRM, vérifiez la longueur (1–32 pas), la grille normale ou en triolets, les liaisons (Ties) et les hauteurs autorisées. Un import PRM refusé préserve les deux patterns.
3. Pour l’export PRM, utilisez les 64 fichiers PRM et un nouveau dossier de sortie distinct et vide. Pour la liste de pas seule, utilisez Step-Anleitung….
4. Après une erreur SysEx, un écart de relecture ou un doute sur l’emplacement de l’instrument, ne confirmez aucune écriture et ne recommencez pas. Relevez l’état et suivez les vérifications du transfert direct.

### search

validation, sauvegarde manquante, export bloqué, erreur de transfert, emplacement cible
