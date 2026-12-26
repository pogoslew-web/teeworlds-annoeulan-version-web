# Teeworlds AnnoeuLan dans le navigateur (prototype)

Le même jeu que `teeworlds.exe`, compilé en WebAssembly. Les joueurs ouvrent une adresse, écrivent un
pseudo et jouent, ensemble avec les joueurs du .exe. Tout reste sur le réseau local.

```
navigateur du joueur  --WebSocket, port 8380-->  Teeworlds-Web.exe  --UDP, sur le même PC-->  teeworlds_srv.exe
```

## Le plus simple

`telechargement/Teeworlds-Web.zip` : décompresser n'importe où, puis double-cliquer sur `Teeworlds Web.exe`. Il ouvre la page
et fait le pont, sans WAMP ni autre programme. Le Panneau LAN (dépôt `site-test-annoeulan`, dossier `panel-lan`) trouve aussi
ce dossier tout seul et peut lancer le jeu à sa place. Les joueurs ouvrent `http://<adresse du PC serveur>/teeworlds`.
Ports des parties : 8304 à 8310.

Le serveur de jeu n'écoute que sur ce PC : seule la page est ouverte au réseau, et `teeworlds.exe` ne voit pas
ces parties.

## Utiliser sans le panneau

Sur le PC serveur : ouvrir une partie avec `teeworlds_srv.exe` (ports 8303 à 8310), puis lancer
`Teeworlds-Web.exe`. Autre port pour la page : `Teeworlds-Web.exe -port 8390`.
`http://<adresse>:8380/?partie=8303` rejoint directement la partie du port 8303.

Il faut un clavier, une souris et un navigateur à jour avec WebGL 2 (Chrome, Edge, Firefox).

## Ce qui change par rapport au .exe

- Rien n'est installé chez le joueur et le jeu ne garde rien : les réglages sont à refaire à chaque visite, et la
  page (15 Mo) est chargée à chaque fois. Le pseudo vient de la page `/teeworlds` (`#pseudo=…`), qui le demande une
  seule fois et le garde dans le navigateur ; l'onglet du jeu le garde aussi tant qu'il est ouvert (F5).
- Pseudo connu : la partie démarre toute seule. Changement de mode : le joueur reste connecté. Serveur redémarré :
  le jeu se reconnecte tout seul pendant deux minutes (`AeRetryUpdate` dans `client.cpp`).
- Fenêtre plus étroite que 4:3 : le jeu reste en 4:3 au milieu, pour que les menus tiennent.
- Pas de « Héberger une partie », de démos, d'éditeur ni de captures d'écran.
- Échap est réservé par le navigateur : il ouvre bien le menu, mais quitte aussi le plein écran. Le clic
  suivant y revient. Avec F11, le plein écran reste.
- Touche **N** : ouvre et ferme le menu sans quitter le plein écran (M sert à la grande carte). Elle se change
  dans Options > Contrôles > Divers > Menu (commande `toggle_menu`). Dans le chat ou un champ de texte, N s'écrit
  normalement.
- Mini-carte (toi et tes coéquipiers) en haut à droite ; **M** enfoncée : grande carte. Touche des classes (**C**)
  affichée en jeu, à changer dans le menu des classes.
- Ctrl+W ferme l'onglet : le navigateur demande d'abord une confirmation.

## Sécurité

- La page ne répond qu'au réseau local, et seulement par une adresse IP, `localhost` ou le nom du PC.
- Le pont ne parle qu'aux ports 8303 à 8310 de son propre PC (avec le panneau : à sa seule partie), n'accepte que sa propre page, et limite
  la taille, le débit et le nombre de connexions.
- Le serveur de jeu voit chaque PC avec une adresse à lui (`192.168.0.10` devient `127.168.0.10`) :
  exclusions et limite de joueurs par PC marchent. Seul `http://localhost:8380/` donne les droits du PC
  serveur (`AeFromServerPc`). Il faut donc le serveur de ce dépôt, pas une version plus ancienne.

## Fabriquer

Il faut Python 3, ninja, Emscripten (7.0 essayé) et Go.

```bash
web/fabriquer.py <dossier emscripten> build-web
cd web/pont && go test ./...
CGO_ENABLED=0 GOOS=windows GOARCH=amd64 go build -trimpath -ldflags "-s -w" -o ../../build-web/Teeworlds-Web.exe .
```

Dossier `teeworlds-web` du Panneau LAN (`<mingw>` : compilation Windows du jeu) :

```bash
scripts/annoeulan_panneau.sh <mingw> dist
```

Le code propre au navigateur : `src/engine/client/backend_webgl.cpp` (dessin), `src/base/web_net.c`
(réseau) et les parties `CONF_PLATFORM_WEB`.
