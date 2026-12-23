<p align="center"><img src="resources/logo.png" width="128" alt="Logo de Hoshi"></p>

# Hoshi

*[English version: README.en.md](README.en.md)*

Hoshi regroupe tous tes jeux dans une seule application, de la NES à la Switch 2, et maintenant la Xbox Series. Il installe et met à jour les émulateurs à ta place, range tes jeux et protège tes sauvegardes. L'interface existe en français et en anglais.

Hoshi ne contient aucun code d'émulation. Il pilote les meilleurs émulateurs open source, chacun maintenu par sa propre équipe :

| Console | Émulateurs pris en charge | Installation et mises à jour |
|---|---|---|
| NES | Mesen, ares | automatiques (GitHub) |
| Super Nintendo | Snes9x, Mesen, ares | automatiques (GitHub) |
| Game Boy, Game Boy Color, Game Boy Advance | mGBA, Mesen, ares | automatiques (GitHub) |
| Nintendo 64 | Rosalie's Mupen GUI (RMG), ares | automatiques (GitHub) |
| Nintendo DS / DSi | melonDS, DeSmuME | automatiques (GitHub) |
| Nintendo 3DS | Azahar, Citra | Azahar automatique ; Citra détecté (projet arrêté) |
| GameCube, Wii | Dolphin | automatiques (site officiel, archive .7z) |
| Wii U | Cemu | automatiques (GitHub) |
| Switch | Eden, Ryujinx (Ryubing), Citron, Lichii | Eden, Lichii et Ryujinx automatiques ; Citron détecté |
| Switch 2 | Lichii (très expérimental), formats `.nup`, `.nsp`, `.xci` | automatiques (GitHub) |
| Xbox Series X|S | XSEmu (très expérimental, Windows), VIctory Launcher et VODKA pour GTA VI, jeux GDK décompressés | automatiques (GitHub) |
| Jeux PC et fan games | aucun : lancés directement | — |

## Démarrage

1. Sous Windows, décompresse `Hoshi-windows-x64.zip` dans un dossier personnel, par exemple `C:\Jeux\Hoshi`. Évite Program Files.
2. Lance `Hoshi.exe`. Windows peut afficher « Windows a protégé votre ordinateur » parce que l'application n'est pas signée : clique sur **Informations complémentaires**, puis **Exécuter quand même**.
3. Au premier lancement, l'écran de bienvenue te demande ta langue et où sont tes jeux. Le choix conseillé crée un dossier `Jeux Nintendo` dans ton dossier personnel.
4. Glisse tes jeux sur la fenêtre : chacun est reconnu, rangé par console et reçoit sa jaquette.
5. Double-clique sur un jeu. Si son émulateur manque, choisis **Installer et jouer**.

### Linux
1. Télécharge `Hoshi-linux-x86_64.AppImage` depuis la page [Releases](https://github.com/kgdivin/hoshi/releases/latest).
2. Rends le fichier exécutable : clic droit > Propriétés > Autoriser l'exécution, ou `chmod +x Hoshi-linux-x86_64.AppImage`.
3. Double-clique dessus. Rien à installer ; il faut une distribution de 2022 ou plus récente (Ubuntu 22.04, Fedora 36, Debian 12…).

- Les émulateurs s'installent en un clic au format AppImage quand leur équipe en publie une. Dolphin n'en publie pas : installe-le par Flatpak ou par ta distribution, Hoshi le retrouve.
- Les émulateurs installés par Flatpak, par ta distribution, ou posés en AppImage dans `~/Applications`, `~/AppImages` ou Téléchargements sont reconnus, avec leurs sauvegardes.
- Les fan games Windows (`Game.exe`) se lancent avec Wine s'il est installé.
- Hoshi peut se mettre à jour tout seul en remplaçant son AppImage, si un dépôt de mises à jour est indiqué dans Paramètres > Mises à jour.

### macOS (bêta)
1. Télécharge `Hoshi-macos.dmg` depuis la page [Releases](https://github.com/kgdivin/hoshi/releases/latest), ouvre-le et glisse Hoshi dans Applications.
2. Au premier lancement, fais un clic droit sur Hoshi > **Ouvrir**, puis confirme : l'application n'est pas signée par un compte développeur Apple.

- La version macOS n'a pas encore été essayée avec de vrais émulateurs : c'est une bêta.
- Hoshi retrouve les émulateurs installés dans Applications (Dolphin, mGBA, melonDS, Azahar, Cemu, Ryujinx…). Leur installation reste manuelle : la page Émulateurs ouvre leur site officiel.
- Fonctionne sur les Mac Intel et Apple Silicon, à partir de macOS 12. La manette n'est pas encore gérée sur Mac.
- Pour mettre à jour, Hoshi ouvre la page de la nouvelle version : remplace l'application dans Applications.

### Xbox Series X|S (Windows, très expérimental)
Hoshi lance les jeux Xbox Series X|S avec [XSEmu](https://github.com/zortos293/XSEmu), un projet open source indépendant qui fait tourner les jeux GDK sur PC.

- Un jeu Xbox est un dossier décompressé qui contient `MicrosoftGame.config`. Glisse ce dossier sur la fenêtre : Hoshi le reconnaît, prend son nom et son logo, et le range dans `Jeux\Xbox Series`.
- Sur la page Émulateurs, **Installer** télécharge XSEmu depuis sa page officielle avec son application, XSEmu Launcher, et le tient à jour. Un XSEmu déjà décompressé (par exemple dans Téléchargements) est reconnu tel quel. Le bouton **Ouvrir XSEmu Launcher** donne accès à ses outils (préparation des shaders, runners, partage de sauvegardes).
- Il faut une carte graphique DirectX 12 récente (Shader Model 6.6 et mesh shaders) et Gaming Services, installé depuis le Microsoft Store. Aucune clé ni BIOS n'est nécessaire.
- C'est très expérimental : beaucoup de jeux plantent ou s'affichent mal, et le premier lancement d'un jeu est long. Les sauvegardes de XSEmu (`%LOCALAPPDATA%\XCL`) sont incluses dans les copies de Hoshi.

### GTA VI avec VIctory (Windows)
Hoshi pilote aussi [VIctory Launcher](https://victory.alxr.eu/), le lanceur de VIctory-NVIDIA, qui fait tourner la version Xbox Series de GTA VI sur PC.

- Ajoute le jeu avec **+ > Ajouter un jeu Xbox Series (dossier)…**, ou glisse son dossier sur la fenêtre. Un dossier avec `MicrosoftGame.config` ou avec `game_scarlett_master.exe` est reconnu.
- Il faut ta propre copie du jeu : un dossier qui contient `game_scarlett_master.exe`. Pour ce jeu, Hoshi choisit VIctory tout seul et lui indique le dossier du jeu (variable `VICTORY_GAME_DIR`) ; les autres jeux Xbox restent sur XSEmu.
- Sur la page Émulateurs, **Installer** télécharge `victory-launcher.exe` depuis sa page GitHub officielle et le tient à jour : les mises à jour sont vérifiées toutes les 6 heures, et tout de suite pour un émulateur nouvellement ajouté à Hoshi. Un `victory-launcher.exe` déjà présent (par exemple dans Téléchargements) est reconnu avec sa version.
- Au premier lancement, VIctory propose de préparer les shaders (environ une heure) ; « Passer » lance le jeu tout de suite. Windows 10 ou 11, carte NVIDIA RTX conseillée.
- Le DLSS, la génération d'images et le compteur de FPS de VIctory se règlent dans **Mon PC > Réglages de jeu** (Hoshi les transmet au lancement) ou dans le menu F1 de VIctory.

### GTA VI avec VODKA (Windows)
[VODKA](https://vodka.build/) est un autre lanceur pour la version Xbox Series de GTA VI, indépendant de VIctory.

- Sur la page Émulateurs, **Installer** télécharge `vodka-win64.zip` depuis son serveur officiel ([git.vodka.build](https://git.vodka.build/skuza/vodka/releases)) et le tient à jour.
- Avant la première partie, clique sur **Ouvrir VODKA Launcher** sur sa carte et installe ses composants dans **Runtimes** (Direct3D 12, et DLSS ou FSR si tu les veux). Les réglages graphiques se font aussi là.
- Pour jouer avec VODKA plutôt qu'avec VIctory, choisis-le pour la console **Xbox Series X|S** (Émulateurs > Émulateur utilisé pour chaque console) ou seulement pour GTA VI dans la fiche du jeu. Hoshi lui indique le dossier du jeu et lance la partie directement (`--play`).
- Le jeu démarre en plein écran sans bordure ; **Alt+Entrée** passe en fenêtre. Carte NVIDIA RTX, ou AMD RX 6000 et plus (expérimental), avec 8 Go de mémoire vidéo ; Windows 10 ou 11.
- Ses sauvegardes (`%LOCALAPPDATA%\larp\data`, ou le dossier `data` à côté de VODKA en mode portable) sont incluses dans les copies de Hoshi.

### Mon PC
La page **Mon PC** analyse ton ordinateur : processeur, mémoire, carte graphique (avec sa mémoire vidéo), DirectX 12 (Shader Model 6.6, mesh shaders) et Vulkan.

- Pour chaque console, elle montre le minimum et le recommandé, et un verdict pour ton PC : **Parfait**, **Jouable** ou **Trop juste**. Passe la souris sur une ligne pour voir ce qui manque. Le verdict apparaît aussi sur la fiche de chaque jeu (« Ton PC : parfait »).
- Les exigences sont une estimation de Hoshi d'après les recommandations des équipes des émulateurs ; tu peux les adapter avec un `requirements.json` dans le dossier de données.
- **Vérificateur de jeux PC.** Tape le nom d'un jeu : Hoshi lit ses exigences minimales et recommandées sur sa page Steam et les compare à ton processeur, ta mémoire, ta carte graphique (et sa mémoire vidéo), DirectX et ton espace disque, ligne par ligne. Les jeux PC de ta bibliothèque reçoivent aussi leur verdict quand Hoshi les retrouve sur Steam.
- **7-Zip.** Hoshi indique s'il est installé (sinon, lien vers le site officiel), pour les jeux livrés en plusieurs archives (`.part1.rar`, `.7z.001`…) : mets toutes les parties dans le même dossier et ouvre la première.

### Réglages de jeu
Dans **Mon PC > Réglages de jeu**, Hoshi règle la carte graphique et le processeur autour de chaque partie, puis remet tout comme avant à la fin :

- **Pour tous les jeux.** Le vrai DLSS n'existe que dans les jeux qui l'intègrent. Pour tous les autres, Hoshi lance avec chaque partie [Magpie](https://github.com/Blinue/Magpie) (gratuit : agrandissement FSR ou NIS de n'importe quelle fenêtre) et [Lossless Scaling](https://store.steampowered.com/app/993090/) (payant : génération d'images pour n'importe quel jeu, Ctrl+Alt+S par défaut) s'ils sont sur ton PC. Il indique aussi ce que propose le pilote de ta carte (NVIDIA Smooth Motion et Image Scaling, AMD Fluid Motion Frames et Radeon Super Resolution) et ouvre l'application NVIDIA ou AMD Adrenalin.
- **FPS de tous les jeux.** Hoshi installe [PresentMon](https://github.com/GameTechDev/PresentMon), l'outil officiel et open source d'Intel qui compte les images de n'importe quel jeu sans rien injecter. Windows demande une autorisation une seule fois (Hoshi ajoute ta session au groupe « Utilisateurs du journal de performances », puis il faut rouvrir ta session). Pour ne pas attendre, « Demander à chaque partie » fait demander l'accord de Windows au lancement de chaque jeu. Chaque partie est mesurée : FPS en direct, minimum, maximum, moyenne et « 1 % bas » ; la moyenne est enregistrée pour le jeu et affichée sur sa fiche.
- **Afficheur de performance.** Une petite fenêtre transparente, dans le coin de ton choix : FPS (en grand, avec min, moyenne, max et 1 % bas), charge et température du processeur et de la carte graphique, mémoire, mémoire vidéo, temps de jeu. **Ctrl+Maj+F** l'affiche ou la cache en pleine partie. La température de la carte vient du pilote NVIDIA ou AMD ; celle du processeur des capteurs que Windows expose, quand le PC en a.
- **Lossless Scaling réglé et activé tout seul.** Avant de le lancer, Hoshi règle son profil « Default » pour ta carte et ton écran (génération d'images ×2, ×3 ou ×4, échelle du flux selon la résolution, compteur de FPS, HDR) en gardant une copie de tes réglages (`Settings.xml.hoshi-backup`). Quand le jeu s'affiche, Hoshi appuie lui-même sur le raccourci de Lossless Scaling.
- **Compteur intégré** de Dolphin et VIctory dans l'image (et MangoHud sous Linux).
- **Arrêter le jeu** depuis Hoshi : bouton **Arrêter le jeu** sur la fiche en grand, ou **Arrêter** dans la bulle en bas de la fenêtre. Hoshi ferme l'émulateur et ce qu'il a lancé.
- **Image.** DLSS et génération d'images (GTA VI avec VIctory), AMD FSR et sa netteté (Ryujinx), résolution interne ×2 à ×4 (Dolphin, Ryujinx).
- **Écran et Windows.** HDR de Windows (tout de suite ou seulement pendant le jeu), Auto HDR, carte graphique la plus puissante pour les émulateurs (portables à deux cartes), optimisations des jeux en fenêtre, Mode Jeu.
- **Processeur.** Priorité de l'émulateur, mode d'alimentation « Hautes performances » pendant le jeu, pas de mise en veille.

### Ocarina of Time en co-op (Windows, expérimental)
Sur la fiche du remake d'Ocarina of Time (Switch 2), le bouton **Jouer en co-op** installe et lance [OoT Co-op](https://github.com/daurosk/oot-remake-multiplayer), un projet de fans indépendant qui permet de jouer en ligne jusqu'à 16.

- Hoshi ne contient rien de ce projet : il télécharge son kit depuis sa page officielle, le décompresse dans le dossier que tu choisis et lance son fichier de démarrage. Le kit se met ensuite à jour tout seul.
- Le kit construit une version PC du jeu à partir de ton propre fichier : 10 à 45 minutes la première fois, environ 60 Go libres, une carte NVIDIA RTX 20 ou AMD RX 6000 au minimum et 16 Go de mémoire.
- Au premier lancement, le kit demande le fichier du jeu : Hoshi a déjà copié son emplacement, il suffit de le coller dans la fenêtre.
- Chaque joueur doit avoir la même version du kit et sa propre copie du jeu. C'est une pré-version : tout ne fonctionne pas encore.

### Plein écran : comment en sortir
Au lancement d'un jeu en plein écran, Hoshi affiche par-dessus le jeu la touche qui permet d'en sortir :
- **F11** : melonDS, Azahar, Citra, Mesen, Eden, Citron, Lichii, Ryujinx. melonDS n'a aucune touche réglée au départ : Hoshi lui règle F11 (« Toggle fullscreen ») avant chaque partie, sauf si tu en as déjà choisi une. Tes touches de jeu se règlent dans son menu **Config > Input and hotkeys**.
- **Alt+Entrée** : Dolphin (Échap arrête le jeu), DeSmuME, Snes9x, Rosalie's Mupen GUI, VODKA.
- **Échap** : mGBA, Cemu.
- ares s'ouvre toujours en fenêtre : il n'a aucune touche réglée au départ pour quitter le plein écran.
- Pour ouvrir tous les jeux en fenêtre, décoche « Lancer les jeux en plein écran » dans les Paramètres.

### Envoyer Hoshi à un ami
Donne-lui le lien de la page [Releases](https://github.com/kgdivin/hoshi/releases/latest) : il y prend le fichier pour Windows, Linux ou macOS, et Hoshi se met ensuite à jour tout seul. Tu peux aussi lui envoyer directement le zip `Hoshi-windows-x64.zip`. Tes jeux, tes réglages et tes sauvegardes ne sont pas dedans : ils sont gardés dans `%APPDATA%\Hoshi` sur ton PC. Ton ami démarre avec l'écran de bienvenue, dans sa langue.

### Tu utilisais Playnest ou Cartouche ?
Hoshi est le nouveau nom de Playnest (et avant lui de Cartouche). Au premier lancement, ta bibliothèque, tes réglages, tes jaquettes et tes émulateurs installés sont repris automatiquement (le dossier `%APPDATA%\Playnest` devient `%APPDATA%\Hoshi`). Ton dossier `Jeux Nintendo` ne bouge pas. Tu peux supprimer l'ancien `Playnest.exe`.

### Accueil et navigation
- Un clic sur le logo Hoshi ramène à l'accueil. Au lancement, une animation fait naître l'étoile de Hoshi (désactivable dans **Paramètres > Lancement et affichage**).
- Les onglets du haut mènent à l'**Accueil**, aux **Jeux**, aux **Émulateurs**, aux **Sauvegardes** et à **Mon PC** (Ctrl+1 à Ctrl+5).
- L'accueil montre en grand le jeu à reprendre, puis tes consoles en constellation, de la NES (1983) à la Switch 2 (2025) : chaque console est une étoile à sa couleur, plus grosse quand elle a plus de jeux. Un clic ouvre ses jeux. Viennent ensuite les rangées « Joués récemment », « Favoris » et « Ajoutés récemment ».
- Dans **Jeux**, les pastilles du haut (toutes les consoles, sur une ou deux lignes) filtrent par catégorie ou par console, et le jeu sélectionné s'affiche en grand, avec son image floutée en fond de fenêtre. **Jouer**, le favori et la fiche du jeu (émulateur, jaquette, contenus) sont à côté.

### Langue
Hoshi suit la langue de Windows : français si Windows est en français, anglais sinon. Pour la changer, clique sur le bouton **FR / EN** en haut à droite (ou **Paramètres > Lancement et affichage > Langue**) : Hoshi se relance aussitôt dans la langue choisie. Les dossiers créés par « Ranger mes fichiers » gardent les noms choisis au premier rangement (`Jeux`, `Mises à jour`… ou `Games`, `Updates`…), même si tu changes de langue ensuite.

## Ce que fait Hoshi

### Émulateurs
- **Détection automatique.** Hoshi reconnaît les émulateurs déjà installés, leur version (même pour un dossier comme `Eden-Windows-v0.2.1-amd64-gcc-standard`) et leur dossier de données. Pour Lichii, la version (par exemple `build-150`) est lue directement dans `lichii.exe`, et Hoshi suit son dossier de données : `%APPDATA%\lichii` pour les builds récentes, `%APPDATA%\eden` pour les plus anciennes.
- **Choix automatique de l'émulateur.** Par défaut, chaque console utilise l'émulateur installé le plus adapté. Par exemple, la 3DS utilise Citra tant qu'Azahar n'est pas installé. Tu peux imposer ton choix par console, ou par jeu.
- **Mises à jour sûres :**
  - vérification quotidienne, avec un badge sur « Émulateurs » quand une mise à jour est disponible ;
  - rien n'est installé sans ton clic ;
  - avant chaque mise à jour, tes sauvegardes sont copiées ;
  - seuls les fichiers du programme sont remplacés : réglages, clés, firmware et dossiers `user/`, `portable/`, `config/` et assimilés ne sont jamais écrasés ;
  - les fichiers remplacés sont gardés : **Revenir à la version précédente** annule la dernière mise à jour ;
  - la mise à jour est refusée si l'émulateur est ouvert, ou si son dossier est protégé en écriture ;
  - la « saveur » installée est conservée : un Eden GCC est mis à jour vers un Eden GCC.
- **Mise à jour depuis un fichier.** Tu as déjà téléchargé la nouvelle version ? Glisse le fichier sur la fenêtre de Hoshi, ou clique sur **Depuis un fichier…** dans la carte de l'émulateur. Ton fichier n'est jamais supprimé.
  - **Archive** (`.zip`, `.7z`) : Hoshi reconnaît l'émulateur d'après son exécutable et applique les mêmes protections qu'une mise à jour automatique (copie des sauvegardes, réglages et clés conservés, retour arrière possible).
  - **Installateur officiel** (`.exe` ou `.msi`, par exemple `azahar-windows-msys2-2126.2-installer.exe`) : Hoshi copie tes sauvegardes, ouvre l'installateur, attend qu'il ait fini, puis retrouve tout seul la nouvelle version. Le retour arrière n'est pas possible dans ce cas.
  - **Application seule** (`azahar.exe`, par exemple) : seul l'exécutable est remplacé, avec retour arrière possible.
- **Fichiers système.** Chaque émulateur affiche l'état de ses clés et de son firmware (✓ ou ✗). **Importer…** copie ton `prod.keys`, `title.keys`, `aes_keys.txt` ou `keys.txt` au bon endroit, et l'ancien fichier est gardé en `.bak`. Hoshi ne télécharge jamais de clés, de BIOS ni de firmware.

### Switch 2 et paquets `.nup`
- Les paquets `.nup` de Lichii sont lus directement : nom du jeu (en français s'il existe), icône, version, ainsi que les mises à jour et DLC qu'ils contiennent (« Dans ce fichier : mise à jour 2.0.0 incluse, 2 DLC inclus »).
- Les « Nintendo Switch 2 Edition » (par exemple Pokémon Legends Z-A) gardent le title ID `0100…` du jeu Switch, mais leur programme est un programme Switch 2. Hoshi lit le NPDM du `.nup` (comme Lichii) et range ces versions dans **Switch 2**, à côté de la version Switch. Pour un `.nsp` ou `.xci` chiffré, « Switch 2 » dans le nom du fichier sert d'indice. Les mises à jour et DLC Switch se rattachent à la version Switch.
- Les jeux Switch 2 décompressés (un dossier `base` avec `exefs` et `romfs`, parfois `updates` à côté) n'ont pas de nom intégré. Hoshi reconnaît les principaux jeux Switch 2 à leur title ID (Mario Kart World, Donkey Kong Bananza, Kirby Air Riders…), sinon il prend le nom du dossier qui les contient.
- Un `.nup` se lance toujours avec Lichii, même si la console utilise un autre émulateur par défaut : Eden, Citron et Ryujinx ne savent pas ouvrir ce format, et ils apparaissent grisés dans le choix de l'émulateur.

### DLC et mises à jour
- Les mises à jour et DLC sont reconnus par leur title ID (`…800` pour une mise à jour, `…001`, `…002` pour les DLC) ou par leur nom (`[DLC]`, `[Update v4.0.0]`, `[UP v2.1.2]`, `[Up v4.0.1]`…), puis rattachés à leur jeu, même quand le nom du jeu n'a pas d'identifiant.
- Dans la grille, chaque jeu porte des pastilles « MàJ 4.0.1 » et « +2 DLC ». Le panneau de détails liste ses contenus ; un clic mène au contenu, et inversement.
- La catégorie **DLC et mises à jour** les montre tous à part, avec leur nom (« The Crown Tundra », « Mise à jour 2.0.2 ») et le jeu auquel ils appartiennent.
- Pour les utiliser avec Eden, Citron, Ryujinx ou Lichii : dans l'émulateur, menu Fichier puis « Installer des fichiers dans la NAND ». Les `.nup` n'en ont pas besoin.

### Jeux PC et fan games
Les fan games qui se lancent sans émulateur (Pokémon Z : La Colère de Zygarde et les autres jeux RPG Maker, Pokémon Essentials, Pokémon SDK, RPG Maker MV/MZ…) ont leur propre catégorie, **Jeux PC et fan games**.
- Ils sont reconnus tout seuls dans tes dossiers de jeux : Hoshi lit leur titre (`Game.ini`, `package.json`) et prend leur écran titre comme image.
- Pour un autre jeu (Unity, Godot…), glisse son `.exe` ou son dossier sur la fenêtre, ou utilise **+ > Ajouter un jeu PC ou un fan game…**. Il reste où il est, et se lance directement depuis son dossier, avec le temps de jeu compté.
- « Ranger mes fichiers » déplace chaque fan game avec tout son dossier (sauvegardes comprises) dans `Jeux\PC`, sauf ceux installés dans Program Files.

### Ajouter de nouveaux jeux
Glisse tes nouveaux jeux (fichiers, dossier entier, ou jeu Switch décompressé avec son dossier `base`) sur la fenêtre de Hoshi, ou clique sur **+** en haut de la bibliothèque. Hoshi reconnaît chaque fichier et le range directement au bon endroit : un jeu Switch dans `Jeux\Switch`, une mise à jour dans `Mises à jour\Switch`, un DLC dans `DLC\Switch`, un `.nup` dans `Jeux\Switch 2`… Tu choisis **Déplacer** (instantané sur le même disque) ou **Copier** (l'original reste en place, pratique depuis une clé USB). Le jeu apparaît aussitôt dans la bibliothèque. Pendant une copie, la bulle en bas de la fenêtre montre où elle en est et le temps restant ; **Arrêter la copie** l'interrompt tout de suite : les jeux déjà copiés restent, le fichier entamé est effacé et l'original ne bouge pas.

Tu peux aussi poser un fichier toi-même n'importe où dans `Jeux Nintendo`, puis appuyer sur F5.

### Ranger mes fichiers
Le bouton **Ranger mes fichiers** sépare tout dans des dossiers distincts, par défaut dans `Jeux Nintendo` de ton dossier personnel :

```
Jeux Nintendo\
  Jeux\Switch\, Jeux\Switch 2\, Jeux\DS\…
  Mises à jour\Switch\
  DLC\Switch\
  Émulateurs\Eden\, Émulateurs\Citra\…
  Sauvegardes\        (copies faites par Hoshi)
```

- Un aperçu montre chaque fichier, son ancien dossier et sa taille avant de commencer.
- Sur le même disque, chaque déplacement est un simple renommage, donc instantané, même pour un `.nup` de 25 Go. Vers un autre disque, le fichier est copié, vérifié, puis l'original est supprimé ; la place libre est contrôlée avant.
- Les jeux gardent leur temps de jeu, leurs favoris et leur jaquette. Les `.sav` posés à côté d'une ROM DS ou N64 suivent le jeu.
- Les émulateurs sont déplacés avec leur dossier `user/`, et Hoshi met à jour leur chemin. Un émulateur ouvert, installé dans Program Files ou posé directement dans Téléchargements reste en place.
- Les dossiers devenus vides sont supprimés, et les dossiers de jeux sont mis à jour. Si tu les avais épinglés dans l'Explorateur Windows, retire ces raccourcis et épingle `Jeux Nintendo` à la place.
- Tout est consigné : **Tout remettre comme avant** replace chaque fichier à son ancien emplacement, même plus tard.

### Outils nécessaires
- **Runtime Visual C++ 2015-2022.** Hoshi vérifie qu'il est présent et en version 14.40 ou plus : les émulateurs récents plantent avec une version plus ancienne. Il l'installe depuis Microsoft si besoin.
- **7-Zip.** Il est téléchargé automatiquement quand une archive `.7z` doit être extraite (Dolphin).
- **Vulkan.** Hoshi vérifie la version disponible et la carte graphique utilisée.

### Sauvegardes
- Il copie dans une archive datée (`data\backups`, ou `Sauvegardes` après un rangement) les sauvegardes de chaque émulateur, ainsi que les `.sav` posés à côté des jeux (DS, N64, Game Boy, Game Boy Advance…).
- Les copies sont automatiques avant chaque mise à jour et chaque semaine. Seules les N dernières copies automatiques sont gardées, et les copies manuelles ne sont jamais supprimées.
- Pour une restauration, tu choisis ce que tu remets en place. L'état actuel est d'abord copié par sécurité, et aucun fichier n'est supprimé.

### Bibliothèque
- Les jeux sont reconnus par leur en-tête, pas seulement par leur extension :
  - GameCube et Wii sont distingués, de même que Switch (`0100…`) et Switch 2 (`0400…`), ou Game Boy et Game Boy Color ;
  - les mises à jour et DLC sont masquées ;
  - les jeux Wii U décryptés et les ExeFS extraits sont pris en charge.
- Le scan est incrémental : après le premier passage, seuls les fichiers nouveaux ou modifiés sont relus.
- Les jaquettes sont téléchargées automatiquement (GameTDB, libretro-thumbnails, boxart d'Eden), pour toutes les consoles. Quand le nom du fichier ne correspond pas exactement, Hoshi cherche le titre le plus proche dans la liste des jaquettes (un nom avec une apostrophe typographique ou un tag de site, un hack N64 qui prend la jaquette du jeu d'origine, une Switch 2 Edition qui prend celle du jeu Switch). Tu peux aussi choisir ta propre image avec **Jaquette…**.
- Le bandeau **Reprendre** affiche en grand le dernier jeu lancé, sur un fond tiré de sa jaquette.
- Tu as aussi les favoris, les jeux récents, le temps de jeu, la recherche sans accents, le plein écran et la navigation à la manette.

### Application
- Hoshi se met à jour depuis tes releases GitHub (**Paramètres > Mises à jour**). Le dossier `data` et le mode portable ne sont jamais touchés, et tout est annulé si la copie échoue.
- Une seule instance est ouverte à la fois, la bibliothèque est enregistrée de façon atomique, et un journal est écrit dans `data\hoshi.log`.
- Les données de Playnest, Cartouche et Omnia, les anciens noms de l'application, sont reprises automatiquement.

## Raccourcis

| Action | Clavier | Manette (XInput) |
|---|---|---|
| Se déplacer | Flèches | Croix ou stick gauche |
| Jouer / valider | Entrée ou double-clic | A |
| Retour | Échap | B |
| Menu du jeu | Clic droit | X |
| Favori | Ctrl+D | Y |
| Console précédente / suivante | Ctrl+PgPréc / Ctrl+PgSuiv | LB / RB |
| Rechercher | Ctrl+F, ou taper directement | |
| Rechercher les nouveaux jeux | F5 | |
| Plein écran | F11 | Start |
| Paramètres | Ctrl+, | |
| Onglets Accueil à Mon PC | Ctrl+1 à Ctrl+5 | |
| Afficheur de performance (en jeu) | Ctrl+Maj+F | |

## Pour les moddeurs

- **Mode portable.** Crée un fichier `portable.txt` à côté de l'exécutable : tout reste alors dans `data\` (bibliothèque, jaquettes, émulateurs installés, copies de sauvegardes, outils). Dans ce mode, garde le dossier `data` quand tu remplaces Hoshi par une nouvelle version.
- **Traduire.** Les textes du code sont en français ; l'anglais est un dictionnaire, `resources/lang/en.json`. `tools/extract_strings.py . resources/lang/en.json` liste les textes qui n'ont pas encore de traduction.
- **Tout est en JSON.** Copie `resources/emulators.json`, `resources/systems.json` ou `resources/requirements.json` dans le dossier de données pour ajouter ton fork, changer des arguments, des chemins de données, la source des mises à jour (`github`, `gitlab` ou `page` web) ou les fichiers système attendus. Les entrées qui ont le même `id` remplacent celles d'origine. Le champ `unsupported` liste les extensions qu'un émulateur ne sait pas ouvrir (par exemple `["nup"]`) : Hoshi choisit alors un autre émulateur pour ces fichiers.
- **Lanceurs dédiés.** Dans `emulators.json`, `requiresFile` réserve un émulateur aux jeux qui contiennent ce fichier (VIctory : `game_scarlett_master.exe`), et `env` lui passe des variables d'environnement avec les mêmes jetons que les arguments. `versionProbe` accepte `pe:ProductVersion` pour lire la version d'un `.exe`.
- **Arguments par émulateur.** Ils se règlent dans la page Émulateurs, avec les jetons `{rom}`, `{romdir}`, `{romname}`, `{emudir}` et `{system}` (nom de la console pour l'émulateur, utile à ares).

## Compiler

Il faut Qt 6.4 ou plus récent (modules Core, Gui avec en-têtes privés, Widgets, Network, Concurrent), CMake 3.21 ou plus et un compilateur C++17.

```sh
# Linux
sudo apt install qt6-base-dev qt6-base-private-dev libsdl2-dev cmake ninja-build
cmake -S . -B build -G Ninja && cmake --build build

# Windows (MSVC + Qt officiel)
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64 && cmake --build build
windeployqt build\Hoshi.exe

# Depuis Linux vers Windows : un seul .exe, avec Qt compilé en statique pour MinGW-w64
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-cross.cmake \
      -DCMAKE_PREFIX_PATH=/opt/qt6-win-static -DQT_HOST_PATH=/usr
```

**GitHub Actions** : à chaque envoi, `.github/workflows/build.yml` compile Hoshi pour Linux (AppImage), Windows (zip) et macOS (dmg), lance les tests de détection, puis lance réellement l'application sur chaque système et vérifie qu'elle affiche sa fenêtre.

**Publier une version** : change le numéro de version dans `CMakeLists.txt`, décris les nouveautés dans `RELEASE_NOTES.md` et envoie sur `main`. Si cette version n'a pas encore été publiée, le workflow crée la release avec les trois fichiers. Hoshi la détecte et propose la mise à jour à tous ceux qui l'utilisent.

**Tests** (avec `-DHOSHI_BUILD_TESTS=ON`) :
- `tests/make_samples.py` crée des en-têtes de jeux synthétiques (aucun contenu de jeu).
- `hoshi_detect_test <dossier>` vérifie la détection et le lancement.
- `hoshi_detect_test --organize-test <copie des échantillons>` range une copie des échantillons, vérifie la bibliothèque, puis annule le rangement.
- `hoshi_detect_test --install-test <dossier d'émulateur>` vérifie, contre un serveur local, la mise à jour, la copie des sauvegardes, le retour arrière et la restauration.

## Licences

- Polices Unbounded et Figtree : SIL Open Font License 1.1.
- Qt 6 est utilisé sous LGPLv3. L'exécutable « un seul fichier » lie Qt statiquement : si tu le redistribues, fournis aussi le code source pour qu'il puisse être relié à une autre version de Qt.
- Les émulateurs, 7-Zip et le runtime Visual C++ appartiennent à leurs auteurs. Ils sont téléchargés depuis leurs sources officielles, uniquement à ta demande.
- « Nintendo », les noms de consoles et de jeux sont des marques de Nintendo. Hoshi n'est pas affilié à Nintendo. Utilise uniquement des jeux et des fichiers système issus de tes propres consoles et cartouches.
