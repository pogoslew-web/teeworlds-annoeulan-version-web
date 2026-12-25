# Ajoute Teeworlds dans le navigateur au Panneau LAN (WampServer), sur le PC serveur. Aucune connexion internet.
# Relancer ce fichier met a jour. Les reglages et les parties du panneau ne sont pas modifies.
param([string]$Wamp = '', [switch]$Simulation)
$ErrorActionPreference = 'Stop'
$ici = $PSScriptRoot
$jeu = 'teeworldsweb'

function Etape($t) { Write-Host "`n> $t" -ForegroundColor Cyan }
function Ok($t) { Write-Host "  $t" -ForegroundColor Green }
function Alerte($t) { Write-Host "  $t" -ForegroundColor Yellow }
function Copier($src, $dest) {
  New-Item -ItemType Directory -Force -Path $dest | Out-Null
  Get-ChildItem -LiteralPath $src -Force | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $dest -Recurse -Force }
}
function Appel($chemin, $donnees = $null) {
  $p = @{ Uri = "http://localhost:$port/api/$chemin"; TimeoutSec = 10; Headers = @{ 'X-AnnoeuLan' = '1' }; UseBasicParsing = $true }
  if ($null -ne $donnees) { $p.Method = 'Post'; $p.ContentType = 'application/json; charset=utf-8'; $p.Body = [Text.Encoding]::UTF8.GetBytes((ConvertTo-Json $donnees -Depth 6)) }
  # la reponse est toujours en UTF-8
  $r = Invoke-WebRequest @p
  return [Text.Encoding]::UTF8.GetString($r.RawContentStream.ToArray()) | ConvertFrom-Json
}
function Ouvert { try { $null = Appel 'session'; return $true } catch { return $false } }

try {
  Write-Host 'Teeworlds dans le navigateur, pour le Panneau LAN'

  Etape 'Recherche du Panneau LAN'
  if (-not $Wamp) {
    $Wamp = Get-PSDrive -PSProvider FileSystem | ForEach-Object { "$($_.Root)wamp64"; "$($_.Root)wamp" } |
      Where-Object { Test-Path -LiteralPath (Join-Path $_ 'serveurs-annoeulan') } | Select-Object -First 1
  }
  if (-not $Wamp) { throw "Le Panneau LAN n'est pas installe sur ce PC. Lance d'abord installer-wamp.bat (depot annoeulan-mods), puis recommence." }
  $serv = Join-Path $Wamp 'serveurs-annoeulan'
  $exe = Join-Path $serv 'Serveurs AnnoeuLan.exe'
  if (-not (Test-Path -LiteralPath $exe)) { throw "Le programme du panneau manque : $exe" }
  $www = Join-Path $Wamp 'www'
  $dest = Join-Path $serv 'teeworlds-web'
  $prog = Join-Path $dest 'Teeworlds-Web.exe'
  Ok $serv
  $port = 8090
  $conf = Join-Path $serv 'donnees/config.json'
  if (Test-Path -LiteralPath $conf) { try { $p = [int]([IO.File]::ReadAllText($conf) | ConvertFrom-Json).port; if ($p) { $port = $p } } catch {} }

  Etape 'Copie du jeu'
  $enCours = @(Get-Process -Name 'Teeworlds-Web', 'teeworlds_partie' -ErrorAction SilentlyContinue | Where-Object { $_.Path -and (Split-Path -Parent $_.Path) -eq $dest })
  if ($enCours.Count) { throw "Une partie est en cours : arrete-la dans le Panneau LAN, puis recommence." }
  Copier (Join-Path $ici 'jeu') $dest
  $fiches = Join-Path $serv 'jeux'
  $fiche = Join-Path $fiches "$jeu.json"
  $neuve = Join-Path (Join-Path $ici 'jeux') "$jeu.json"
  $change = -not (Test-Path -LiteralPath $fiche) -or ([IO.File]::ReadAllText($fiche) -ne [IO.File]::ReadAllText($neuve))
  New-Item -ItemType Directory -Force -Path $fiches | Out-Null
  Copy-Item -LiteralPath $neuve -Destination $fiche -Force
  Ok $dest

  Etape 'Lien des joueurs : /teeworlds'
  $lien = Join-Path $www 'teeworlds'
  $page = Join-Path $lien 'index.php'
  if (-not (Test-Path -LiteralPath $www)) { Alerte "Dossier www absent : les joueurs utiliseront l'adresse affichee dans le panneau." }
  elseif ((Test-Path -LiteralPath $lien) -and -not ((Test-Path -LiteralPath $page) -and ([IO.File]::ReadAllText($page) -match 'teeworldsweb'))) {
    Alerte "Le dossier $lien existe deja et n'est pas a nous : il n'est pas touche. Renomme-le, puis recommence."
  } else { Copier (Join-Path (Join-Path $ici 'www') 'teeworlds') $lien; Ok $lien }

  Etape 'Pare-feu de Windows'
  if ($Simulation) { Ok 'Simulation : pas de regle.' }
  else {
    try {
      $regle = "advfirewall firewall add rule name=`"AnnoeuLan - Teeworlds-Web.exe`" dir=in action=allow program=`"$prog`" profile=any remoteip=localsubnet"
      $cmd = "/c netsh advfirewall firewall delete rule name=all dir=in program=`"$prog`" & netsh $regle"
      $r = Start-Process cmd.exe -ArgumentList $cmd -Verb RunAs -WindowStyle Hidden -Wait -PassThru
      if ($r.ExitCode) { throw 'netsh' }
      Ok 'Les PC du reseau local peuvent ouvrir le jeu.'
    } catch { Alerte 'Regle non ajoutee. Dans le panneau : Reglages > Autoriser dans le pare-feu.' }
  }

  Etape 'Ajout dans le panneau'
  if ($change -and (Ouvert)) {
    # le panneau ne lit les fiches de jeux qu'au demarrage ; les parties en cours continuent
    try { $null = Appel 'local/replace' @{} } catch {}
    for ($i = 0; $i -lt 40 -and (Ouvert); $i++) { Start-Sleep -Milliseconds 250 }
    if (Ouvert) { throw "Quitte le panneau (icone pres de l'horloge), puis recommence." }
    Start-Sleep -Milliseconds 700
  }
  if (-not (Ouvert)) {
    Start-Process -FilePath $exe -ArgumentList '-discret' -WorkingDirectory $serv | Out-Null
    for ($i = 0; $i -lt 60 -and -not (Ouvert); $i++) { Start-Sleep -Milliseconds 500 }
    if (-not (Ouvert)) { throw "Le panneau ne repond pas : ouvre-le avec le raccourci « Panneau LAN », puis recommence." }
  }
  $null = Appel 'local/install' @{ game = $jeu; dir = $dest }
  $etat = Appel 'state'
  if (-not @($etat.servers | Where-Object { $_.game -eq $jeu -and -not $_.host }).Count) {
    $libres = (Appel "options?game=$jeu&install=$([uri]::EscapeDataString($dest))").ports
    $null = Appel 'servers' @{ game = $jeu; install = $dest; public = $true; autoRestart = $true; settings = @{}; ports = $libres }
    Ok 'Serveur « Teeworlds » cree.'
  } else { Ok 'Le serveur Teeworlds existe deja, ses reglages sont gardes.' }

  Write-Host "`nC'est pret." -ForegroundColor Green
  Write-Host '  1. Ouvre le Panneau LAN, onglet Serveurs de jeux.'
  Write-Host '  2. Clique sur Demarrer, sur la carte Teeworlds.'
  Write-Host "  3. Les joueurs ouvrent http://$($etat.ip)/teeworlds"
} catch {
  Write-Host "`nERREUR : $($_.Exception.Message)" -ForegroundColor Red
  exit 1
}
