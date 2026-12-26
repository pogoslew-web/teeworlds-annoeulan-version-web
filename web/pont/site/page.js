"use strict";
// La page de départ : charge le jeu, demande le pseudo, puis lance le jeu dans la page.
// Seule la touche du menu des classes est retenue dans ce navigateur : ni cookie, ni cache (voir aussi les en-têtes du pont).
const $ = id => document.getElementById(id);
let jeu = null, enJeu = false, partie = 0;

// Le pseudo vient du site (annoeulan-games/teeworlds web/ ajoute #pseudo=…&retour=…). Ensuite il reste dans le nom de cet
// onglet, oublié à sa fermeture : ni F5 ni la fin d'une partie ne le redemandent.
let garde = {nom: "", site: false, auto: false, retour: ""};
// la page qui amène aux parties : un chemin de ce serveur, rien d'autre
const chemin = r => typeof r === "string" && /^\/(?![\/\\])/.test(r) ? r : "/teeworlds/";
try {
	const g = JSON.parse(window.name);
	if (g && typeof g.nom === "string")
		garde = {nom: g.nom, site: !!g.site, auto: !!g.auto, retour: chemin(g.retour)};
} catch {}
const ancre = new URLSearchParams(location.hash.slice(1)), venu = ancre.get("pseudo");
if (venu) {
	garde = {nom: venu, site: true, auto: true, retour: chemin(ancre.get("retour"))};
	history.replaceState(null, "", location.pathname+location.search);
}
function garder(plus) {
	Object.assign(garde, plus);
	window.name = JSON.stringify(garde);
}

// la touche choisie dans le jeu pour changer de classe
const CLE = "annoeulan-touche-classe", TOUCHE = /^(?:(?:shift|ctrl|alt)\+)?[^\s"';\\#]{1,20}$/;
function touche() {
	try {
		const t = localStorage.getItem(CLE) || "";
		return TOUCHE.test(t) ? t : "";
	} catch { return ""; }
}
function retenirTouche(t) {
	try {
		if (t !== "c" && TOUCHE.test(t))
			localStorage.setItem(CLE, t);
		else
			localStorage.removeItem(CLE);
	} catch {}
}

function erreur(texte) {
	$("message").textContent = texte;
	$("message").className = "erreur";
	$("jouer").textContent = "Impossible de jouer";
	$("jouer").disabled = true;
}

function progres(texte) {
	const m = /\((\d+)\/(\d+)\)/.exec(texte || "");
	if (m && +m[2])
		$("avance").style.width = 100*m[1]/m[2]+"%";
}

// l'adresse demandée (?partie=8303), sinon la seule partie de cette page, sinon la liste du jeu
async function chercherPartie() {
	const p = new URLSearchParams(location.search).get("partie") || "";
	if (/^\d{4,5}$/.test(p))
		return +p;
	return +(await (await fetch("partie.json", {cache: "no-store"})).json()).port || 0;
}

// le joueur quitte : la page repart de zéro, si le PC serveur est toujours là
function quitter() {
	enJeu = false;
	garder({auto: false});
	fetch("partie.json", {cache: "no-store"}).then(() => location.reload(), () => {
		document.exitFullscreen?.().catch(() => {});
		$("accueil").hidden = false;
		erreur("La partie est fermée. Recharge la page (F5) quand l'organisateur l'a relancée.");
	});
}

async function charger() {
	const essai = document.createElement("canvas").getContext("webgl2");
	if (!essai)
		return erreur("Ce navigateur n'a pas WebGL 2. Mets Chrome, Edge ou Firefox à jour, et active l'accélération graphique.");
	essai.getExtension("WEBGL_lose_context")?.loseContext();
	if (matchMedia("(pointer: coarse)").matches && !matchMedia("(any-pointer: fine)").matches)
		$("message").textContent = "Il faut un clavier et une souris pour jouer.";
	try {
		partie = await chercherPartie();
		jeu = await Teeworlds({
			canvas: $("canvas"),
			setStatus: progres,
			print: t => console.log(t),
			printErr: t => console.warn(t),
			aeEnd: quitter,
			aeClassKey: retenirTouche,
			onAbort: () => { enJeu = false; $("accueil").hidden = false; erreur("Le jeu s'est arrêté. Recharge la page (F5)."); },
		});
	} catch (e) {
		console.error(e);
		return erreur("Le jeu n'a pas pu se charger. Vérifie le câble réseau, puis recharge la page (F5).");
	}
	$("barre").hidden = true;
	$("jouer").textContent = "Jouer";
	$("jouer").disabled = false;
	if (garde.auto && pseudo())
		lancer();
}

// au plus 15 octets, comme dans le jeu
function pseudo() {
	let nom = $("pseudo").value.replace(/[\u0000-\u001f\u007f]/g, "").trim();
	while (new TextEncoder().encode(nom).length > 15)
		nom = [...nom].slice(0, -1).join("");
	return nom;
}

$("carte").addEventListener("submit", e => {
	e.preventDefault();
	if (!pseudo())
		return $("pseudo").focus();
	if (!jeu || enJeu)
		return;
	// pseudo changé ici : le site le retient aussi, pour les prochaines fois
	if (garde.site && pseudo() !== garde.nom) {
		garder({nom: pseudo()});
		location.href = "http://"+location.hostname+chemin(garde.retour)+"?partie="+(partie || location.port)+"#pseudo="+encodeURIComponent(pseudo());
		return;
	}
	lancer();
});

function lancer() {
	const nom = pseudo();
	garder({nom, auto: true});
	if ($("plein").checked)
		document.documentElement.requestFullscreen?.().catch(() => {});
	enJeu = true;
	$("accueil").hidden = true;
	$("canvas").focus();
	// laisse la page se redessiner avant le chargement des images
	setTimeout(() => {
		const args = [
			'player_name "'+nom.replace(/\\/g, "\\\\").replace(/"/g, '\\"')+'"',
			"gfx_fullscreen 0", "gfx_vsync 1", "gfx_limitfps 0", "gfx_fsaa_samples 0", "gfx_highdpi 0",
			"cl_auto_demo_record 0", "cl_auto_screenshot 0", "cl_languagefile languages/french.json", "snd_buffer_size 1024", "cl_show_welcome 0", "inp_grab 1", "joystick_enable 0"];
		if (touche())
			args.push("unbind c", 'bind "'+touche()+'" class_menu');
		if (partie)
			args.push("connect 127.0.0.1:"+partie);
		try {
			jeu.callMain(args);
		} catch (e) {
			// emscripten quitte main() ainsi, la boucle du jeu continue
			if (e !== "unwind")
				throw e;
		}
	}, 50);
}

// Ctrl+W, F5 ou retour en pleine partie : le navigateur demande d'abord
addEventListener("beforeunload", e => { if (enJeu) e.preventDefault(); });
addEventListener("pagehide", () => { if (enJeu) jeu._ae_web_leave(); });
// Échap quitte aussi le plein écran du navigateur : le clic suivant y revient
addEventListener("mousedown", () => {
	if (enJeu && $("plein").checked && !document.fullscreenElement)
		document.documentElement.requestFullscreen?.().catch(() => {});
}, true);
$("canvas").addEventListener("contextmenu", e => e.preventDefault());

// Une page cachée ne reçoit plus d'images à dessiner : une horloge garde la connexion en vie
const horloge = new Worker(URL.createObjectURL(new Blob(["setInterval(() => postMessage(0), 100)"])));
horloge.onmessage = () => { if (enJeu && document.hidden) jeu._ae_web_hidden_tick(); };

$("pseudo").value = garde.nom;
$("pseudo").value = pseudo();
garde.nom = $("pseudo").value;
if (garde.nom)
	$("jouer").focus();
charger();
