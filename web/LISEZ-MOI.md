# Teeworlds AnnoeuLan dans le navigateur (prototype)

Le même jeu que `teeworlds.exe`, compilé en WebAssembly. Les joueurs ouvrent une adresse, écrivent un
pseudo et jouent, ensemble avec les joueurs du .exe. Tout reste sur le réseau local.

```
navigateur du joueur  --WebSocket, port 8380-->  Teeworlds-Web.exe  --UDP, sur le même PC-->  teeworlds_srv.exe
```

## Avec le Panneau LAN (le plus simple)

`telechargement/Teeworlds-Web-PanneauLAN.zip`, à décompresser sur le PC serveur, puis `INSTALLER.bat`, une seule
fois. Ensuite : Panneau LAN > Serveurs de jeux > carte « Teeworlds » > **Démarrer**. Les joueurs ouvrent
`http://<adresse du PC serveur>/teeworlds`. Ni le panneau ni le site ne sont modifiés :

- `web/panneau/jeux/teeworldsweb.json` : la fiche du jeu, que le panneau lit dans son dossier `jeux` ;
- `web/panneau/www/teeworlds/index.php` : le lien des joueurs. Il demande au panneau les parties ouvertes et y
  amène le joueur (plusieurs : il choisit ; aucune : la page attend) ;
- `Teeworlds-Web.exe -port 8303 -partie <réglages>.cfg` : lancé par le panneau, ouvre la page (TCP) et le
  serveur de jeu `teeworlds_partie.exe` (UDP) sur le même numéro de port. Les deux s'arrêtent ensemble.

Le serveur de jeu n'écoute que sur ce PC (`bindaddr 127.0.0.1`) : seule la page est ouverte au réseau, et
`teeworlds.exe` ne voit pas ces parties.

## Utiliser sans le panneau

Sur le PC serveur : ouvrir une partie avec `teeworlds_srv.exe` (ports 8303 à 8310), puis lancer
`Teeworlds-Web.exe`. Autre port pour la page : `Teeworlds-Web.exe -port 8390`.
`http://<adresse>:8380/?partie=8303` rejoint directement la partie du port 8303.

Il faut un clavier, une souris et un navigateur à jour avec WebGL 2 (Chrome, Edge, Firefox).

## Ce qui change par rapport au .exe

- Rien n'est gardé chez le joueur : ni cookie, ni stockage, ni cache. Pseudo et réglages sont à refaire
  à chaque visite, et la page (15 Mo) est chargée à chaque fois.
- Pas de « Héberger une partie », de démos, d'éditeur ni de captures d'écran.
- Échap est réservé par le navigateur : il ouvre bien le menu, mais quitte aussi le plein écran. Le clic
  suivant y revient. Avec F11, le plein écran reste.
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

Zip du Panneau LAN (`<mingw>` : compilation Windows du jeu) :

```bash
scripts/annoeulan_panneau.sh <mingw> dist build-web/Teeworlds-Web.exe
```

Le code propre au navigateur : `src/engine/client/backend_webgl.cpp` (dessin), `src/base/web_net.c`
(réseau) et les parties `CONF_PLATFORM_WEB`.
