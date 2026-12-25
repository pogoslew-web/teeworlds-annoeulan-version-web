![Teeworlds AnnoeuLan Edition](datasrc/ui/gui_logo.png)

Teeworlds AnnoeuLan Edition
===========================

Mod de Teeworlds 0.7.5 (client et serveur) pour les LAN AnnoeuLan : six classes,
chacune avec son arme, en DM, TDM, CTF et dans le nouveau mode ZONE. Le jeu classique
reste disponible, et des bots peuvent compléter les équipes.

| Classe | Arme | Munitions | Retour d'une munition | Effet |
|---|---|---|---|---|
| Sniper | Fusil de précision | 5 | 4 s | 7 dégâts, très longue portée |
| Médecin | Pistolet de soin | 10 | 0,7 s | soigne un coéquipier à distance |
| Ingénieur | Tourelle déployable | 1 | 10 s | tire toute seule, une à la fois |
| Soutien | Lance-mine | 3 | 4 s | 3 mines de proximité au maximum |
| Chimiste | Lanceur toxique | 6 | 1,8 s | flaque qui ralentit et empoisonne |
| Assaut | Canon de répulsion | 4 | 1,5 s | repousse les ennemis |

Marteau et pistolet sont toujours disponibles. La classe se choisit dans le menu
(touche `C`) ou dans le chat (`/classe sniper`, `/medecin`...) ; la
nouvelle classe est active à la réapparition suivante (ou tout de suite avec
`sv_ae_instant_class 1`).

**[Télécharger le jeu pour Windows (zip)](telechargement/Teeworlds-AnnoeuLan-windows.zip)**

Pour les joueurs : [fiche à imprimer (PDF)](other/annoeulan/portable/Fiche-joueur-AnnoeuLan.pdf).

Dans le zip Windows, `teeworlds.exe` est le jeu et `teeworlds_srv.exe` le serveur.
Un double-clic sur le serveur ouvre une fenêtre dans le style du jeu : mode, cartes,
réglages, puis joueurs connectés, changement de carte et arrêt. Avec des paramètres
(`teeworlds_srv.exe -f serveur.cfg`), c'est le serveur habituel en ligne de commande.
Sous Linux, la fenêtre s'ouvre avec `./teeworlds "cl_ae_server_ui 1"`.

Le bouton « Héberger une partie » du menu du jeu ouvre la même fenêtre.

**Pour le PC serveur, trois archives indépendantes.** Chacune marche seule ; sur le même PC, elles se trouvent toutes seules.

| Archive | Contenu | Installer |
|---|---|---|
| [Teeworlds-Web.zip](telechargement/Teeworlds-Web.zip) | le jeu dans le navigateur | décompresser, double-clic sur `Teeworlds Web.exe` (sans WAMP) |
| [Panneau-LAN.zip](telechargement/Panneau-LAN.zip) | panneau et serveurs de jeux | décompresser, `installer-wamp.bat` |
| [Site-AnnoeuLan-Mods.zip](telechargement/Site-AnnoeuLan-Mods.zip) | le site des joueurs | décompresser, `installer-wamp.bat` (WAMP nécessaire) |

Les joueurs n'installent rien : ils ouvrent `http://<adresse du PC serveur>/teeworlds`. Les anciennes archives sont dans
`telechargement/ancien/`. Fabrication : `serveurs/source/archives.sh` du dépôt annoeulan-mods.

**Version navigateur (prototype)** : `Teeworlds-Web.exe`, sur le PC serveur à côté du serveur de jeu,
donne le jeu dans une page web (`http://<adresse du PC serveur>:8380/`). Les joueurs n'installent et
n'enregistrent rien. Fonctionnement et fabrication : [web/LISEZ-MOI.md](web/LISEZ-MOI.md).

**À une LAN AnnoeuLan** (avec le Panneau LAN du dépôt annoeulan-mods sur le PC serveur), les
parties se lancent depuis le PC serveur : sur les autres PC, le bouton « Héberger une partie »
disparaît et `teeworlds_srv.exe` refuse de démarrer (ou s'arrête). Le jeu demande la règle au panneau sur le réseau local
(UDP, port 8302 : « AELAN? », réponse « AELAN1 host=0 »). Sans panneau sur le
réseau, tout le monde peut héberger comme d'habitude. Code : `src/engine/shared/ae_hostpolicy.cpp`.
Le panneau donne aussi le numéro du zip qu'il a (`AE_BUILD` dans `src/game/version.h`, écrit dans
`data/annoeulan-version.txt`) : un joueur qui a un zip plus ancien voit « Ta version est ancienne :
télécharge la nouvelle sur le site de la LAN ». Incrémente `AE_BUILD` à chaque nouveau zip.
À chaque fin de partie, le serveur écrit le score dans sa sortie (`ae_result begin teams=… red=… blue=…`,
une ligne `ae_result player team=… score=… name=…` par joueur, puis `ae_result end`) : le Panneau LAN
s'en sert pour proposer le résultat des matchs de tournoi.
**Tuer un joueur** : sur le PC qui fait tourner le serveur, le menu du jeu (Échap > Players) a un bouton
« Tuer » à côté de chaque joueur. Le joueur réapparaît aussitôt, sans perdre de point, et le chat affiche
« X a été tué par l'organisateur ». Le serveur vérifie que la demande vient bien de son PC (adresse locale) :
les autres PC n'ont pas le bouton et la commande leur est refusée. En console : `ae_kill <numéro>`
(aussi le bouton « Tuer » de la page des serveurs de jeux du Panneau LAN).
**Se suicider** : chaque joueur a un bouton « Se suicider » dans le menu du jeu (Échap > Game), sous
les boutons d'équipe, quand il est dans la partie. C'est la commande `kill` du jeu : réapparition
3 secondes plus tard et 1 point en moins, comme d'habitude (une touche peut aussi servir :
Settings > Controls > Respawn).
**Tir allié** : la case « Tir allié » de la fenêtre « Héberger une partie » (et de la page des serveurs du
Panneau LAN) règle `sv_teamdamage`. Les armes de classe tirées à la main la respectent aussi (onde de
l'Assaut, flaque du Chimiste) ; tourelles et mines visent toujours les seuls ennemis, le Médecin soigne
toujours son équipe. La fiche du joueur (PDF) a une page « Nouveautés ».

Trois cartes sont faites pour le mod : **Givrefolie** (neige, DM, TDM, ZONE), **Cactorama**
(désert, DM, TDM, ZONE) et **Lianapolis** (jungle, CTF, ZONE). Elles s'ouvrent dans l'éditeur du jeu.

**Choix des cartes** : toutes les cartes se jouent dans tous les modes. Seule la capture du
drapeau demande une carte avec deux drapeaux. La liste a des filtres : originales ou custom,
taille, décor, arènes ou cartes avec drapeaux.

Le jeu montre un vrai nom pour les cartes de Teeworlds. Toute autre carte de `data/maps`
porte la marque « custom ». Les fichiers gardent leur nom : il faut toujours écrire `dm1`
dans une configuration ou une commande.

| Fichier | Nom | Fichier | Nom | Fichier | Nom | Fichier | Nom |
|---|---|---|---|---|---|---|---|
| `dm1` | Verdurette | `dm7` | Luciolia | `ctf1` | Herbeval | `ctf5` | Nuagîles |
| `dm2` | Taupinia | `dm8` | Crevaglace | `ctf2` | Glacefort | `ctf6` | Piranhia |
| `dm3` | Frimabourg | `dm9` | Mygalia | `ctf3` | Sablenuit | `ctf7` | Prairivale |
| `dm6` | Sablopuits | `lms1` | Survival | `ctf4` | Ravinelle | `ctf8` | Lunaliane |

**Réseau** : le serveur envoie les positions 50 fois par seconde (25 dans le jeu d'origine).
Pour revenir à 25 : `sv_high_bandwidth 0`.

**Garder la zone** (`sv_gametype zone`) : une équipe seule dans la zone gagne un point par
seconde, personne ne marque si les deux y sont. Le serveur trouve lui-même des places
équitables sur n'importe quelle carte.

**Bots** : ils occupent les places vides et laissent leur place aux joueurs. Ils jouent
tous les modes et toutes les classes. Un serveur vide n'en a aucun ; 16 bots utilisent
environ 1 à 2 % d'un cœur de processeur.

**Tournoi** (16 joueurs au maximum) : tout se pilote depuis la fenêtre du serveur, onglet
« Tournoi ». Trois formules : chacun pour soi, équipes fixes (toutes se rencontrent, puis
une finale) ou équipes mélangées à chaque carte. Le serveur place les joueurs, lance les
matchs, compte les points et change de carte. Les équipes qui attendent sont prévenues une
minute avant leur tour. L'organisateur peut mettre en pause, rejouer, corriger un score ou
déclarer un forfait. Le tournoi est enregistré dans `tournoi.txt` : après un arrêt ou une
panne, il reprend au même match. Chaque tournoi terminé garde son classement et ses scores
dans un fichier daté du dossier `resultats`, à relire avec le bouton « Résultats ».

![La fenêtre du serveur pendant un tournoi](other/annoeulan/tournoi.png)

À la fin d'une partie, un écran récompense les meilleurs joueurs. Chaque arme de classe a
ses propres sons, fabriqués par un script (aucun enregistrement extérieur).

Réglages du serveur
-------------------

| Option | Défaut | Rôle |
|---|---|---|
| `sv_ae_classes` | 1 | 1 = classes, 0 = Teeworlds classique |
| `sv_ae_instant_class` | 0 | 0 = nouvelle classe à la réapparition, 1 = tout de suite (3 s entre deux changements) |
| `sv_ae_class_limit` | 0 | modes en équipes : joueurs au plus pour une même classe dans une équipe, 0 = sans limite (la fenêtre du serveur propose 2) |
| `sv_ae_bots` | 0 | les bots complètent la partie jusqu'à ce nombre de joueurs, 0 = aucun |
| `sv_ae_bot_level` | 2 | 1 = facile, 2 = normal, 3 = difficile |
| `sv_ae_zone_time` | 60 | mode ZONE : secondes avant que la zone change de place, 0 = jamais |
| `sv_ae_tour` | 0 | 1 = tournoi de `tournoi.txt`, réglé par la fenêtre du serveur |
| `sv_ae_lan_only` | 1 | seuls les joueurs du réseau local sont acceptés |
| `sv_ae_medic_selfheal` | 0 | le médecin se soigne s'il n'a pas de coéquipier à portée |
| `sv_ae_destructible` | 1 | tourelles et mines destructibles par les ennemis |

Côté client : `cl_ae_scope` (caméra du sniper, 1 par défaut).

Où est quoi
-----------

- `src/game/annoeulan.h` : classes, textes et valeurs d'équilibrage ; dégâts et
  munitions dans `datasrc/content.py`.
- `src/game/server/annoeulan.cpp`, `src/game/server/entities/ae_deployables.cpp` :
  règles du jeu, tourelle, mines, flaques.
- `src/game/server/ae_bots.cpp`, `ae_nav.cpp` : les bots et leurs chemins ;
  `gamemodes/zone.cpp` : le mode ZONE ; `src/game/ae_zone.h` : forme de la zone.
- `src/game/client/components/ae_classmenu.cpp` : menu des classes.
- `src/game/client/components/ae_effects.cpp` : lueurs, étincelles, fumée et débris des
  armes ; 768 particules au plus, dessinées en une seule fois.
- `src/game/client/components/menus_aeserver.cpp` : fenêtre du serveur ; elle pilote
  `teeworlds_srv` par un tube privé (`src/engine/shared/ae_process.cpp`).
- `src/game/ae_tournament.cpp` : règles, points et fichier du tournoi ;
  `src/game/server/ae_tourhost.cpp` : son déroulement sur le serveur ;
  `menus_aetour.cpp` : ses pages dans la fenêtre ; `ae_tour.cpp` : ses écrans en jeu.
- `src/game/client/ae_theme.h` : couleurs de tous les menus ;
  `menus_start.cpp` : accueil ; `menus_aelan.cpp` : parties de la LAN.
- `scripts/annoeulan_maps.py` : fabrique les trois cartes du mod.
- `scripts/annoeulan_sounds.py` : fabrique les sons.
- `scripts/annoeulan_art.py` : dessins vectoriels des armes, objets et icônes.
- `scripts/annoeulan_assets.py` : en fait la planche `datasrc/annoeulan.png` (2048×2048,
  avec les images de lumière) et `datasrc/annoeulan2.png` (armes du jeu de base) ; demande Chromium, Pillow et numpy.
- `scripts/annoeulan_test.sh` : tests automatiques (classes, bots, zone, récompenses,
  tournois complets avec une panne au milieu).
- `scripts/annoeulan_package.sh` : zip portable Windows.

Police des menus : [Nunito](datasrc/fonts/Nunito-LICENSE) (licence SIL OFL).

Construire le zip Windows (sous Linux, avec mingw-w64)
------------------------------------------------------

Copier `sdl` et `freetype` de
[teeworlds-libs](https://github.com/teeworlds/teeworlds-libs) dans `other/`, puis :

    cmake -G Ninja -S . -B build-win -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw64.toolchain
    ninja -C build-win
    scripts/annoeulan_package.sh build-win dist

Le mod se compile avec CMake ; les anciens fichiers `bam` n'ont pas été adaptés.

---

<a href="https://repology.org/metapackage/teeworlds/versions">
    <img src="https://repology.org/badge/vertical-allrepos/teeworlds.svg" alt="Packaging status" align="right">
</a>

Teeworlds ![GitHub Actions](https://github.com/teeworlds/teeworlds/workflows/Build/badge.svg)
=========

A retro multiplayer shooter
---------------------------

Teeworlds is a free online multiplayer game, available for all major
operating systems. Battle with up to 16 players in a variety of game
modes, including Team Deathmatch and Capture The Flag. You can even
design your own maps!

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software. See license.txt for full license
text including copyright information.

Please visit https://www.teeworlds.com/ for up-to-date information about
the game, including new versions, custom maps and much more.

Originally written by Magnus Auvinen.


Building on Linux or macOS
==========================

Installing dependencies
-----------------------

    # Debian/Ubuntu
    sudo apt install build-essential cmake git libfreetype6-dev libsdl2-dev libpnglite-dev libwavpack-dev python3

    # Fedora
    sudo dnf install @development-tools cmake gcc-c++ git freetype-devel pnglite-devel python3 SDL2-devel wavpack-devel

    # Arch Linux (doesn't have pnglite in its repositories)
    sudo pacman -S --needed base-devel cmake freetype2 git python sdl2 wavpack

    # macOS
    brew install cmake freetype sdl2


Downloading repository
----------------------

    git clone https://github.com/teeworlds/teeworlds --recurse-submodules
    cd teeworlds

    # If you already cloned the repository before, use:
    # git submodule update --init


Building
--------

    mkdir -p build
    cd build
    cmake ..
    make

On subsequent builds, you only have to repeat the `make` step.

You can then run the client with `./teeworlds` and the server with
`./teeworlds_srv`.


Build options
-------------

The following options can be passed to the `cmake ..` command line (between the
`cmake` and `..`) in the "Building" step above.

`-GNinja`: Use the Ninja build system instead of Make. This automatically
parallizes the build and is generally **faster**. (Needs `sudo apt install
ninja-build` on Debian, `sudo dnf install ninja-build` on Fedora, and `sudo
pacman -S --needed ninja` on Arch Linux.)

`-DDEV=ON`: Enable debug mode and disable some release mechanics. This leads to
**faster** builds.

`-DCLIENT=OFF`: Disable generation of the client target. Can be useful on
headless servers which don't have graphics libraries like SDL2 installed.


Building on Windows with Visual Studio
======================================

Download and install some version of [Microsoft Visual
Studio](https://www.visualstudio.com/) (as of writing, MSVS Community 2017)
with the following components:

* Desktop development with C++ (on the main page)
* Python development (on the main page)
* Git for Windows (in Individual Components → Code tools)

Run Visual Studio. Open the Team Explorer (View → Team Explorer, Ctrl+^,
Ctrl+M). Click Clone (in the Team Explorer, Connect → Local Git Repositories).
Enter `https://github.com/teeworlds/teeworlds` into the first input box. Wait
for the download to complete (terminals might pop up).

Wait until the CMake configuration is done (watch the Output windows at the
bottom).

Select `teeworlds.exe` in the Select Startup Item… combobox next to the green
arrow. Wait for the compilation to finish.

For subsequent builds you only have to click the button with the green arrow
again.


Building on Windows with MinGW
==============================

Download and install MinGW with at least the following components:

- mingw-developer-toolkit-bin
- mingw32-base-bin
- mingw32-gcc-g++-bin
- msys-base-bin

Also install [Git](https://git-scm.com/downloads) (for downloading the source
code), [Python](https://www.python.org/downloads/) and
[CMake](https://cmake.org/download/).

Open CMake ("CMake (cmake-gui)" in the start menu). Click "Browse Source"
(first line) and select the directory with the Teeworlds source code. Next,
click "Browse Build" and create a subdirectory for the build (e.g. called
"build"). Then click "Configure". Select "MinGW Makefiles" as the generator and
click "Finish". Wait a bit (until the progress bar is full). Then click
"Generate".

You can now build Teeworlds by executing `mingw32-make` in the build directory.


Building with bam, guides for all operating systems
===================================================

You can also compile Teeworlds with bam, a custom build system. Instructions
for that can be found at https://www.teeworlds.com/?page=docs&wiki=hacking.
