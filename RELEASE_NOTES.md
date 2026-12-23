## Télécharger

| Système | Fichier | Pour le lancer |
|---|---|---|
| Windows | `Hoshi-windows-x64.zip` | Décompresse le zip et lance `Hoshi.exe`. Si Windows affiche « Windows a protégé votre ordinateur », clique sur **Informations complémentaires**, puis **Exécuter quand même**. |
| Linux | `Hoshi-linux-x86_64.AppImage` | Rends le fichier exécutable (clic droit > Propriétés > Autoriser l'exécution, ou `chmod +x`), puis double-clique dessus. |
| macOS (bêta) | `Hoshi-macos.dmg` | Ouvre le fichier, glisse Hoshi dans Applications. Au premier lancement, fais un clic droit sur Hoshi > **Ouvrir**. |

## Nouveautés de la 4.3.2

- **VODKA : nouveau serveur** : le projet a quitté GitHub. Hoshi installe maintenant VODKA et le met à jour depuis son serveur officiel, [git.vodka.build](https://git.vodka.build/skuza/vodka/releases) (la dernière version publiée est la 0.9.0). Le bouton « Site officiel » de sa carte ouvre [vodka.build](https://vodka.build/). Tu n'as rien à faire : au prochain lancement, Hoshi propose la mise à jour de VODKA comme d'habitude.
- **Serveurs Forgejo et Gitea** : Hoshi sait lire les versions publiées sur ce type de serveur, ce qui permet d'ajouter d'autres projets hébergés ailleurs que sur GitHub.
- Quand la source de mise à jour d'un émulateur change, Hoshi la revérifie tout de suite, sans attendre les 6 heures habituelles.
- Si un serveur répond autre chose qu'une liste de versions (page de contrôle, panne…), le message d'erreur le dit clairement.

## Nouveautés de la 4.3.1

- **Mises à jour automatiques** : Hoshi est maintenant publié sur [github.com/kgdivin/hoshi](https://github.com/kgdivin/hoshi). Il y vérifie les nouvelles versions et propose de les installer (Paramètres > Mises à jour).

## Nouveautés de la 4.3.0

- **VODKA** : deuxième lanceur pour GTA VI (version Xbox Series), à côté de VIctory. Hoshi l'installe et le met à jour depuis sa page GitHub officielle, lui indique le dossier du jeu et lance la partie directement. Le bouton **Ouvrir VODKA Launcher** donne accès à ses composants et à ses réglages graphiques.
- **Choix du lanceur pour GTA VI** : l'émulateur choisi pour la console Xbox Series X|S est maintenant respecté s'il s'agit de VIctory ou de VODKA. Avant, VIctory passait toujours en premier dès qu'il était installé.
- **Page Émulateurs** : sur les cartes qui ont beaucoup de boutons (XSEmu, VODKA), les boutons passent à la ligne au lieu de déborder hors de la fenêtre.

## Nouveautés de la 4.2.0

- **DeSmuME** : deuxième émulateur Nintendo DS, à côté de melonDS. Il s'installe et se met à jour depuis sa page GitHub officielle, et se choisit par console ou par jeu.
- **Plus de plein écran bloqué** : au lancement d'un jeu en plein écran, une bulle par-dessus le jeu indique la touche pour en sortir (F11, Alt+Entrée ou Échap selon l'émulateur).
- **melonDS** : il n'avait aucune touche réglée, pas même pour quitter le plein écran. Hoshi lui règle F11 avant chaque partie (sauf si tu en as déjà choisi une) ; tes réglages d'origine sont gardés à côté, en `melonDS.toml.hoshi-backup`.
- **ares** s'ouvre en fenêtre : il n'a aucune touche réglée pour quitter le plein écran.

## Nouveautés de la 4.1.2

- **Ajout d'un jeu en dossier (Xbox, Switch décompressé…) même quand le dossier est retenu.** Si Windows refuse de déplacer le dossier d'un bloc (fenêtre de l'Explorateur ouverte dessus, programme lancé depuis ce dossier, antivirus), Hoshi déplace ses fichiers un par un, toujours instantanément sur le même disque. Si un fichier est vraiment ouvert, tout revient à sa place : le jeu n'est jamais coupé en deux.
- **Message clair** : Hoshi dit quel fichier bloque et, quand Windows le sait, quel programme l'a ouvert (par exemple VIctory Launcher ou l'Explorateur), au lieu de « utilisé par un autre programme ou protégé ».

## Nouveautés de la 4.1.1

- **FPS de tous les jeux : l'autorisation marche.** Hoshi ajoute ta session au groupe Windows avec les fonctions de Windows (et plus avec PowerShell, qui échouait selon les comptes). Déjà membre : c'est reconnu. Après l'accord, Hoshi indique qu'il reste à rouvrir ta session.
- **« Demander à chaque partie »** : pour avoir les FPS sans rouvrir ta session, Windows demande ton accord au lancement de chaque jeu.
- **Arrêter une copie** : bouton **Arrêter la copie** dans la bulle pendant l'ajout de jeux, progression en Go et temps restant. Le rangement s'arrête tout de suite (plus « après ce fichier »). Fermer Hoshi pendant une copie demande d'abord s'il faut l'arrêter. Le fichier entamé est effacé, l'original ne bouge pas.
- **Beaucoup plus fluide** : le fond étoilé est composé hors de l'interface et change en fondu court, les cartes de jeux, la constellation et le grand panneau du jeu sont dessinés une fois puis recopiés, les mesures de l'afficheur de performance ne bloquent plus Hoshi. Un dessin complet de la fenêtre prend deux à quatre fois moins de temps.

## Nouveautés de la 4.1.0

- **FPS dans tous les jeux** avec PresentMon (outil officiel d'Intel, installé par Hoshi) : FPS en direct, min, max, moyenne et 1 % bas. La moyenne est enregistrée pour chaque jeu.
- **Afficheur de performance** refait : températures du processeur et de la carte graphique, statistiques de FPS, plus de texte qui se chevauche.
- **Lossless Scaling** réglé automatiquement pour ta carte et ton écran, et activé tout seul quand le jeu s'affiche.
- **Vérificateur de jeux PC** de Hoshi (exigences de la page Steam), et 7-Zip détecté.
- **Arrêter le jeu** depuis Hoshi.
- **Jeux Xbox** : ajout par dossier, reconnaissance d'un dossier avec `game_scarlett_master.exe`, toutes les consoles visibles dans les pastilles.
- **Mises à jour** : VIctory et tout émulateur nouvellement ajouté sont vérifiés tout de suite, puis toutes les 6 heures.
- Clic sur le logo pour revenir à l'accueil, nouvelle animation d'ouverture.

## Nouveautés de la 4.0.0 : Playnest devient Hoshi

- **Nouveau nom, nouveau logo, nouvelle interface.** Onglets en haut, ciel étoilé qui reprend l'image du jeu sélectionné, consoles en constellation sur l'accueil, jaquettes avec le titre posé dessus, bouton Jouer en forme d'astre, polices Unbounded et Figtree. Ta bibliothèque et tes réglages de Playnest sont repris automatiquement.
- **Mon PC.** Analyse du processeur, de la mémoire, de la carte graphique, de DirectX 12 et de Vulkan, avec pour chaque console le minimum, le recommandé et un verdict (Parfait, Jouable, Trop juste). Liens vers Can You Run It et 7-Zip pour les jeux PC.
- **Réglages de jeu.** Afficheur de performance (Ctrl+Maj+F), compteurs de FPS, Magpie et Lossless Scaling lancés avec chaque jeu, DLSS et génération d'images pour VIctory, FSR et résolution pour Ryujinx et Dolphin, HDR, carte graphique la plus puissante, priorité et mode hautes performances pendant le jeu.
- **VIctory Launcher (GTA VI).** Installé, mis à jour et choisi automatiquement pour GTA VI.
- **Plus rapide.** Jaquettes décodées directement à la bonne taille, rafraîchissements regroupés, titres mis en cache.

## Nouveautés de la 3.4.0

- **Xbox Series X|S (Windows, très expérimental).** Hoshi reconnaît les jeux Xbox Series décompressés (un dossier avec `MicrosoftGame.config`), avec leur nom et leur logo, et les lance avec [XSEmu](https://github.com/zortos293/XSEmu), un projet open source indépendant.
- XSEmu s'installe et se met à jour depuis la page Émulateurs, avec son application XSEmu Launcher (bouton **Ouvrir XSEmu Launcher**). Un XSEmu déjà décompressé sur ton PC est reconnu.
- Il faut une carte graphique DirectX 12 récente (Shader Model 6.6 et mesh shaders) et Gaming Services. Beaucoup de jeux plantent encore ou s'affichent mal.

Hoshi ne fournit ni jeux, ni clés, ni BIOS.

---

**English.** New in 3.4.0: Xbox Series X|S support (Windows, very experimental). Unpacked GDK games (a folder with `MicrosoftGame.config`) are recognized with their name and logo and run with [XSEmu](https://github.com/zortos293/XSEmu), an independent open-source project, which Hoshi installs and updates along with its XSEmu Launcher. It needs a recent DirectX 12 GPU (Shader Model 6.6 and mesh shaders) and Gaming Services. Hoshi provides no games, keys or BIOS.
