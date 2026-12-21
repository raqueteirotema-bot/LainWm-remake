$set 1 #BaseDisplay

1 %s:  Erreur de X %s(%d) opcodes %d/%d\n  ressource 0x%lx\n
2 %s: signal %d capturé\n
3 arrêt du programme\n
4 annulation... ponte du fichier core\n
5 BaseDisplay::BaseDisplay: échec de la connexion à X\n
6 BaseDisplay::BaseDisplay: impossible d'attribuer close-on-exec à l'affichage\n
7 BaseDisplay::eventLoop(): suppression d'une mauvaise fenêtre de la queue\n

$set 2 #Basemenu

1 Menu de Blackbox

$set 3 #Configmenu

1 Options de configuration
2 Mode de convergence
3 Disposition des fenêtres
4 Lissage d'images
5 Déplacement opaque des fenêtres
6 Maximization complète
7 Convergence de la nouvelle fenêtre
8 Convergence de la dernière fenêtre
9 Cliquer pour converger
10 Convergence souple
11 Premier plan automatique
12 Disposition futée (Lignes)
13 Disposition futée (Colonnes)
14 Disposition en cascade
15 De gauche à droite
16 De droite à gauche
17 De haut en bas
18 De bas en haut

$set 4 #Icon

1 Icones

$set 5 #Image

1 BImage::render_solid: Erreur de création de pixmap\n
2 BImage::renderXImage: Erreur de création de XImage\n
3 BImage::renderXImage: Image non endossée\n
4 BImage::renderPixmap: Erreur de création de pixmap\n
5 BImageControl::BImageControl: Taille des couleurs parentes invalide%d (%d/%d/%d) - coupe\n
6 BImageControl::BImageControl: Erreur d'allocation des couleurs parentes\n
7 BImageControl::BImageControl: Echec d'allocation de couleur %d/%d/%d\n
8 BImageControl::~BImageControl: Cache pixmap - abandon %d pixmaps\n
9 BImageControl::renderImage: Cache important, nettoyage conséquent\n
10 BImageControl::getColor: Erreur de lecture de couleur: '%s'\n
11 BImageControl::getColor: Erreur d'allocation,couleur: '%s'\n

$set 6 #Screen

1 BScreen::BScreen: Occurence d'une erreur pendant une requête vers X.\n  \
Un autre gestionnaire de fenêtres est déjà lancé %s.\n
2 BScreen::BScreen: Gestion de l'écran %d avec le visuel 0x%lx, profondeur %d\n
3 BScreen::LoadStyle(): Impossible de charger la police de caractère '%s'\n
4 BScreen::LoadStyle(): Impossible de charger la police de caractère initiale.\n
5 %s: Fichier de menu vide\n
6 xterm
7 Redémarrer
8 Sortie
9 BScreen::parseMenuFile: [exec] Erreur, pas d'indication de menu &/ou de commande definie\n
10 BScreen::parseMenuFile: [exit] Erreur, aucune indication de menu définie\n
11 BScreen::parseMenuFile: [style] Erreur, pas d'indication de menu &/ou de nom de fichier\
defini\n
12 BScreen::parseMenuFile: [config] Erreur, aucune indication de menu définie\n
13 BScreen::parseMenuFile: [include] Erreur, aucun nom de fichier défini\n
14 BScreen::parseMenuFile: [include] Erreur, '%s' est un fichier invalide\n
15 BScreen::parseMenuFile: [submenu] Erreur, aucune indication de menu définie\n
16 BScreen::parseMenuFile: [restart] Erreur, aucune indication de menu définie\n
17 BScreen::parseMenuFile: [reconfig] Erreur, aucune indication de menu définie\n
18 BScreen::parseMenuFile: [stylesdir/stylesmenu] Erreur, aucun répertoire défini\n
19 BScreen::parseMenuFile: [stylesdir/stylesmenu] Erreur, '%s' est un répertoire \
invalide\n
20 BScreen::parseMenuFile: [stylesdir/stylesmenu] Erreur, '%s' est inexistant\n
21 BScreen::parseMenuFile: [workspaces] Erreur, aucune indication de menu définie\n
22 0: 0000 x 0: 0000
23 X: %4d x Y: %4d
24 L: %4d x H: %4d


$set 7 #Slit

1 Slit
2 Orientation du Slit
3 Disposition du Slit

$set 8 #Toolbar

1 00:00000
2 %02d/%02d/%02d
3 %02d.%02d.%02d
4  %02d:%02d 
5 %02d:%02d %sm
6 p
7 a
8 Barre d'outils
9 Bâptème du bureau courant
10 Disposition de la barre d'outils

$set 9 #Window


1 BlackboxWindow::BlackboxWindow: Génération 0x%lx\n
2 BlackboxWindow::BlackboxWindow: Echec de XGetWindowAttributres\n
3 BlackboxWindow::BlackboxWindow: Impossible de trouver l'écran de la fenêtre racine0x%lx\n
4 Inconnu
5 BlackboxWindow::mapRequestEvent() pour 0x%lx\n
6 BlackboxWindow::unmapNotifyEvent() pour 0x%lx\n
7 BlackboxWindow::unmapnotifyEvent: réattribue 0x%lx à la fenêtre principale\n

$set 10 #Windowmenu

1 Redirige vers...
2 Ombrage
3 Iconifie
4 Maximize
5 Résurrection
6 Réduit
7 Epingle
8 Massacre
9 Ferme

$set 11 #Workspace

1 Bureau %d

$set 12 #Workspacemenu

1 Bureaux
2 Nouveau bureau
3 Supprimer le dernier

$set 13 #blackbox

1 Blackbox::Blackbox: Aucun écran exploitable n'a été trouvé, annulation\n
2 Blackbox::process_event: MapRequest pour 0x%lx\n

$set 14 #Common

1 Oui
2 Non

3 Orientation
4 Horizontal
5 Vertical

6 Toujours au-dessus

7 Disposition
8 En haut à gauche
9 Au centre à gauche
10 En bas à gauche
11 En haut au centre
12 En bas au centre
13 En haut à droite
14 Au centre à droite
15 En bas à droite

$set 15 #main

1 Erreur: '-rc' nécessite un argument\n
2 Erreur: '-display' nécessite un argument\n
3 Attention: impossible d'attribuer la variable d'environnement 'DISPLAY'\n
4 Blackbox %s: (c) 1997 - 2000 Brad Hughes\n\n\
  -display <chaîne>\t\tutilise la connexion à l'affichage.\n\
  -rc <chaîne>\t\t\tutilise un autre fichier de configuration.\n\
  -version\t\t\taffiche la version et quitte.\n\
  -help\t\t\t\taffiche ce texte d'aide et quitte.\n\n
5 Options de compilation:\n\
  Debugging\t\t\t%s\n\
  Interlacing:\t\t\t%s\n\
  Shape:\t\t\t%s\n\
  Slit:\t\t\t\t%s\n\
  8bpp Ordered Dithering:\t%s\n\n

$set 16 #bsetroot

1 %s: Erreur: il faut préciser: -solid, -mod, -gradient\n
2 %s 2.0: (c) 1997-2000 Brad Hughes\n\n\
  -display <chaîne>        	connexion à l'écran\n\
  -mod <x> <y>             	schéma\n\
  -foreground, -fg <couleur> 	couleur au premier plan\n\
  -background, -bg <couleur> 	couleur au second plan\n\n\
  -gradient <texture>      	texture du dégradé\n\
  -from <couleur>            	couleur de départ du dégradé\n\
  -to <couleur>              	couleur d'arrivé du dégradé\n\n\
  -solid <couleur>           	couleur pleine\n\n\
  -help                    	affiche ce texte d'aide et quitte\n

