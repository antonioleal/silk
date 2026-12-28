// The help text in French: a translation of helptext.cpp, topic by topic.
// Keep it in step with the English text.
#include "helptext.h"

namespace silk {

const std::vector<HelpTopic>& helpTopicsFr() {
    static const std::vector<HelpTopic> topics = {
        {"Vue d'ensemble", R"(
<h2>Utiliser Silk</h2>
<p>Silk est une interface pour les gestionnaires de paquets de Slackware <b>slapt-get</b>,
<b>slapt-src</b>, <b>sbopkg</b> et <b>slackpkg</b>. Il exécute pour vous ceux qui sont
activés, affiche leurs résultats dans des listes et vous laisse cocher ce qu'il faut mettre
à jour, installer ou supprimer.</p>
<ul>
<li>Lancé sans arguments, Silk ouvre cette fenêtre. Avec des arguments
(<tt>silk u</tt>, <tt>silk s name</tt> ...) il fonctionne uniquement dans le terminal ; voir
<i>Mode terminal</i>.</li>
<li>La fenêtre s'exécute sous votre utilisateur. La première fois qu'un gestionnaire de
paquets doit s'exécuter, Silk demande une fois le mot de passe administrateur et lance un
petit assistant qui s'exécute en tant que root et n'accepte qu'un ensemble fixe
d'actions.</li>
<li>Après chaque installation, mise à jour ou suppression, Silk vérifie lui-même les
paquets installés et vous dit si quelque chose ne s'est pas terminé.</li>
<li>Tout ce que fait Silk est enregistré dans le journal d'activité ; voir
<i>Journal d'activité et problèmes</i>.</li>
</ul>
<p>Choisissez un sujet à gauche.</p>
)"},
        {"Onglet Slackware", R"(
<h2>Slackware</h2>
<p>Tous les paquets de la version de Slackware : les séries principales, <i>extra</i>,
<i>pasture</i> et <i>testing</i>, avec la version la plus récente de <i>patches</i>.</p>
<ul>
<li><b>Série</b> : n'afficher qu'une série.</li>
<li><b>Seulement les paquets non installés</b> (coché par défaut) : masquer ce qui est
installé et à jour. Décochez pour voir toute la version.</li>
<li><b>Filtre</b> : n'afficher que les noms ou descriptions contenant le texte.</li>
<li>La colonne État indique <i>non installé</i>, <i>installé</i> ou <i>version plus ancienne
installée</i>.</li>
<li><b>Installer la sélection</b> utilise slackpkg ou slapt-get, celui qui vient en premier
parmi les outils activés ; la note au-dessus de la liste dit lequel. Un paquet installé dans
la version listée est réinstallé (décochez <b>Seulement les paquets non installés</b> pour le
voir).</li>
<li><b>Retenir la sélection</b> et <b>Retenus...</b> : empêcher des paquets d'être mis à jour,
comme dans l'<i>Onglet Mises à jour</i>. Un paquet est retenu dans la liste de Silk et à la
fois dans la <tt>blacklist</tt> de slackpkg et dans l'<tt>EXCLUDE=</tt> de slapt-get (ceux qui
sont activés), quel que soit celui qui l'installe.</li>
</ul>
<p>La liste vient des listes de paquets que slackpkg (ou slapt-get) télécharge. Si l'onglet
dit qu'elle est introuvable, cherchez des mises à jour une fois avec l'un d'eux activé.</p>
)"},
        {"Onglet Mises à jour", R"(
<h2>Mises à jour</h2>
<p>Silk s'ouvre sur cet onglet.</p>
<ul>
<li><b>Chercher des mises à jour</b> demande à chaque gestionnaire de paquets activé, dans
l'ordre défini dans les Préférences, quels paquets installés ont des versions plus
récentes.</li>
<li><b>Actualiser d'abord les données des dépôts</b> : télécharger les listes de paquets des
outils avant de chercher (recommandé ; décochez pour chercher rapidement avec les listes que
vous avez).</li>
<li>À droite de la barre d'état : <b>Données actualisées il y a 2 heures</b> (l'actualisation la plus ancienne des outils activés),
ou <b>État des miroirs : 1 avertissement</b> en ambre. Laissez la souris dessus pour voir le
miroir de chaque outil, quand ses données ont été actualisées et la date de l'entrée la plus
récente de son ChangeLog, ainsi que les avertissements : un miroir qu'une actualisation n'a
pas pu joindre, des données non actualisées depuis 7 jours ou plus, ou un miroir de
Slackware en retard (l'entrée la plus récente de son ChangeLog est plus ancienne que celle
d'une autre source de la même version, p. ex. la source OFFICIAL de slapt-get, bien qu'il ait
été actualisé plus d'un jour après). Cliquez dessus pour écrire la même chose dans le journal. Les avertissements vont aussi dans le journal après chaque recherche.
Silk ne contacte aucun serveur pour cela : il lit ce que les outils ont téléchargé. sbopkg
conserve les dates des fichiers du serveur, donc l'heure de son actualisation n'est connue
qu'une fois que Silk l'a actualisé.</li>
<li>Chaque ligne est une mise à jour proposée par un outil, dans la couleur de l'outil. Le
même paquet peut apparaître deux fois quand deux outils le proposent ; mettez-le à jour avec
l'un d'eux et l'autre ligne disparaît.</li>
<li>Cochez celles que vous voulez et appuyez sur <b>Mettre à jour la sélection</b>. Silk
demande d'abord ; voir <i>Installer, mettre à jour, supprimer</i>.</li>
<li>Un petit triangle jaune avec un point d'exclamation entre la case et le nom :
le ChangeLog du paquet marque un changement
depuis la version installée comme correctif de sécurité (<tt>(* Security fix *)</tt>). Le
nombre au-dessus de la liste dit combien il y en a. Faites un clic droit sur la ligne pour
lire les changements dans l'onglet <b>Changelog</b> (voir <i>Informations sur le
paquet</i>).</li>
<li><b>Retenir la sélection</b> retient les paquets cochés : Silk les ajoute à sa propre
liste (<tt>~/.config/silk-held</tt>) et ne les propose ni ne les met plus à jour, quel que
soit l'outil, slapt-src compris. Une ligne de slackpkg, slapt-get ou sbopkg est aussi
ajoutée à la liste propre de cet outil (la <tt>/etc/slackpkg/blacklist</tt> de slackpkg,
l'<tt>EXCLUDE=</tt> de slapt-get dans <tt>slapt-getrc</tt>, la <tt>/etc/sbopkg/blacklist</tt>
de sbopkg), pour que l'outil l'écarte aussi dans le terminal. <b>Retenus...</b> liste les
paquets retenus et où chacun est retenu ; cochez ceux à libérer (de toutes les listes) et
cherchez à nouveau des mises à jour pour les voir. Les motifs dans les listes des outils
(p. ex. <tt>kernel-.*</tt>) se modifient dans <i>Fichier &gt; Configuration des
outils</i>. Les deux boutons sont aussi dans les onglets <i>Slackware</i>, <i>Rechercher
&amp; installer</i> et <i>Installés</i>.</li>
</ul>
<p>Les ChangeLogs sont ceux que les outils téléchargent quand ils s'actualisent : celui de
slackpkg (et des dépôts de slackpkg+), celui de slapt-get et celui de sbopkg. slapt-src n'en
garde aucun, donc ses mises à jour n'ont pas de changelog. Le ChangeLog de SlackBuilds.org ne
marque aucun correctif de sécurité, donc les mises à jour de sbopkg ne sont jamais
marquées.</p>
<p>La colonne <b>Série / Catégorie</b> montre la série de Slackware (a, ap, kde, ...) des
paquets de Slackware lui-même et la catégorie de SlackBuilds.org (audio, games, system, ...)
des SlackBuilds : les lignes de sbopkg et de slapt-src, et les paquets installés compilés par
un script SBo (étiquette de compilation <tt>_SBo</tt>). Les catégories viennent des copies du
dépôt de sbopkg et de slapt-src. Les autres paquets n'ont ni l'une ni l'autre. Les onglets
Rechercher &amp; installer et Installés ont la même colonne.</p>
<p>La colonne <b>Description</b> montre la description courte du paquet, comme dans les
onglets Slackware et Rechercher &amp; installer. Un paquet nouveau plutôt qu'une mise à jour
(les nouveaux paquets de slackpkg) a une colonne <b>Installé</b> vide.</p>
)"},
        {"Onglet Rechercher & installer", R"(
<h2>Rechercher &amp; installer</h2>
<ul>
<li>Tapez un nom (lettres, chiffres et <tt>. _ + -</tt>) et appuyez sur <b>Entrée</b> ou
<b>Rechercher</b>. Tous les gestionnaires de paquets activés sont interrogés.</li>
<li>Les lignes montrent l'outil, la version proposée, la version installée (s'il y en a une)
et une description. Pour les SlackBuilds, la version proposée est donnée en entier, avec
architecture, compilation et étiquette (p. ex. <tt>1.5.5-x86_64-1_SBo</tt>), comme
l'installée, pour pouvoir comparer les deux.</li>
<li>Cochez des paquets et appuyez sur <b>Installer la sélection</b>. Les paquets cochés lors
de recherches précédentes restent cochés dans la liste, pour qu'une seule installation
réunisse plusieurs recherches. Un paquet déjà installé
est mis à jour quand une version plus récente est proposée ; un paquet de slackpkg ou
slapt-get installé dans la même version est réinstallé (<tt>slackpkg reinstall</tt>,
<tt>slapt-get --install --reinstall</tt>).</li>
<li><b>Retenir la sélection</b> et <b>Retenus...</b> : empêcher des paquets d'être mis à jour,
comme dans l'<i>Onglet Mises à jour</i>.</li>
</ul>
<p>Un paquet de SlackBuilds.org peut en général être compilé avec slapt-src ou avec sbopkg :
la colonne Outil dit quelle ligne est laquelle.</p>
)"},
        {"Onglet Installés", R"(
<h2>Installés</h2>
<ul>
<li>Tous les paquets installés, avec version, origine (Slackware, SlackBuilds.org, ...),
série ou catégorie (voir <i>Onglet Mises à jour</i>) et description. La description est celle
que porte le paquet lui-même, donc vos propres compilations ont aussi la leur.</li>
<li><b>Série</b> : n'afficher qu'une série de Slackware. <b>Catégorie</b> : n'afficher qu'une
catégorie de SlackBuilds.org, ou <i>(autres)</i> : les paquets qui n'ont ni série ni
catégorie, comme les paquets tiers et vos propres compilations. Choisir une valeur dans l'un
remet l'autre sur <i>Toutes</i>.</li>
<li><b>Filtre</b> : tapez une partie d'un nom, d'une description, d'une origine, d'une série
ou d'une catégorie (p. ex. <tt>kde</tt>, <tt>games</tt>, <tt>editor</tt>).</li>
<li><b>Recharger</b> : relire la liste (Silk le fait aussi après chaque changement).</li>
<li>Cochez des paquets et appuyez sur <b>Supprimer la sélection</b>. Silk avertit quand
d'autres paquets installés ont besoin de ce que vous supprimez.</li>
<li><b>Retenir la sélection</b> et <b>Retenus...</b> : empêcher des paquets d'être mis à jour,
comme dans l'<i>Onglet Mises à jour</i>. Les paquets installés sont retenus dans la liste
propre de Silk, quel que soit l'outil qui les a installés.</li>
</ul>
)"},
        {"Listes : souris et touches", R"(
<h2>Travailler avec les listes</h2>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><b>Cliquer sur une case</b></td><td>cocher ou décocher le paquet</td></tr>
<tr><td><b>Double-cliquer sur une ligne</b></td><td>la cocher ou la décocher (dans les listes de
la fenêtre principale ; dans les listes des fenêtres d'informations sur le paquet et de
Bibliothèques manquantes, il ouvre les informations du paquet)</td></tr>
<tr><td><b>Espace</b> ou <b>Entrée</b></td><td>cocher les lignes sélectionnées (en sélectionner
plusieurs avec Maj + flèches ou Maj + clic) ; si elles sont toutes cochées, les
décocher</td></tr>
<tr><td><b>Maj + clic</b></td><td>cocher (ou décocher) toutes les lignes de la dernière cliquée
jusqu'à celle-ci</td></tr>
<tr><td><b>Clic droit sur un paquet</b>, ou la touche <b>Menu</b> (Maj + F10)</td><td>ouvrir ses
informations (voir <i>Informations sur le paquet</i>) ; cela fonctionne dans toutes les listes
de paquets</td></tr>
<tr><td><b>Cliquer sur un titre de colonne</b></td><td>trier selon cette colonne ; cliquer à
nouveau pour inverser</td></tr>
<tr><td><b>Tout sélectionner / Ne rien sélectionner</b></td><td>cocher toutes les lignes que les
filtres affichent, ou décocher toutes les lignes cochées</td></tr>
<tr><td><b>Ctrl + A</b></td><td>cocher toutes les lignes que les filtres affichent, comme <b>Tout
sélectionner</b>, et les mettre en surbrillance (Espace les décoche alors toutes)</td></tr>
<tr><td><b>Ctrl + Maj + A</b></td><td>décocher toutes les lignes cochées, comme <b>Ne rien
sélectionner</b></td></tr>
<tr><td><b>Alt + 1</b> ... <b>Alt + 4</b></td><td>afficher l'onglet Slackware, Mises à jour,
Rechercher &amp; installer ou Installés</td></tr>
</table>
<p>Un paquet coché reste toujours dans la liste, quels que soient le filtre, le choix de
Série ou de Catégorie ou la recherche : cochez des paquets, changez le filtre (ou
recherchez à nouveau), cochez-en d'autres et traitez-les tous en une fois. Un paquet que
vous décochez et que les filtres masqueraient reste visible jusqu'à ce qu'ils
changent.</p>
<p>Les couleurs des lignes indiquent quel gestionnaire de paquets les a proposées ; elles se
règlent dans les Préférences.</p>
)"},
        {"Installer, mettre à jour, supprimer", R"(
<h2>Avant et après un changement</h2>
<p>Appuyer sur <b>Installer</b>, <b>Mettre à jour</b> ou <b>Supprimer la sélection</b> ouvre
une confirmation qui liste les paquets. Rien ne se passe tant que vous ne répondez pas
<b>Oui</b>. Faites un clic droit sur un paquet de la liste (ou appuyez sur la touche Menu)
pour voir ses informations ; cette fenêtre reste au premier plan jusqu'à ce que vous la
fermiez.</p>
<p>Avant cela, Silk vérifie l'espace disque libre là où les outils vont écrire : leurs
répertoires de téléchargement, les répertoires de compilation des SlackBuilds (le
<tt>TMP</tt> de sbopkg, p. ex. <tt>/tmp/SBo</tt>, et le <tt>BUILDDIR</tt> de slapt-src), les
sources et paquets compilés de sbopkg, et <tt>/</tt>, où les paquets sont installés. Quand un
système de fichiers a moins de 5 Go libres et que des SlackBuilds y sont compilés, ou moins de
1 Go sinon, Silk dit lequel et demande : <b>Annuler</b> (libérez de la place, p. ex. avec
<i>Fichier &gt; Vider les caches</i>) ou <b>Démarrer quand même</b> (sans problème quand les
paquets sont petits).</p>
<ul>
<li><i>Les paquets en italique</i> sont ajoutés par les outils : des dépendances qui seront
aussi installées ou compilées, ou d'autres paquets que slapt-get met à jour au passage. Silk
les trouve en interrogeant d'abord les outils (slapt-get et slapt-src) ou en lisant lui-même
les dépendances des SlackBuilds (sbopkg, qui ne gère pas les dépendances).</li>
<li>Avertissements en orange : les paquets que slapt-get <b>supprimerait</b> à cause de
conflits, les problèmes signalés par les outils et, lors d'une suppression, les paquets
installés qui ont besoin de ce que vous supprimez : ceux qui le déclarent (SlackBuilds,
paquets de slapt-get) et ceux dont les programmes ou bibliothèques utilisent ses
bibliothèques partagées, ce qui couvre aussi les paquets de Slackware lui-même. Une
bibliothèque qu'un autre paquet installé fournit aussi ne compte pas.</li>
<li>Les dépendances SlackBuild manquantes (sbopkg, slapt-src) ont une case et sont cochées :
décochez-en une pour l'<b>ignorer</b>, p. ex. quand un autre paquet fournit déjà ce qu'elle
apporte (<tt>nodejs24-bin</tt> au lieu de <tt>nodejs22</tt>). Silk montre en orange ce qui
ne sera pas compilé ; la compilation peut échouer sans lui. On dit alors à slapt-src de ne
pas chercher de dépendances (<tt>-n</tt>), et Silk lui donne celles qui restent
cochées.</li>
<li>Les SlackBuilds (sbopkg, slapt-src) sont listés et compilés dans l'<b>ordre des
dépendances</b> : chacun après les paquets dont il a besoin parmi ceux à compiler, aussi à
travers d'autres (si A a besoin de B et B a besoin de C et D, sélectionner A, B, C et D
compile C, D, B, A). Les paquets qui ne dépendent pas les uns des autres gardent l'ordre de
la liste.</li>
<li>Lors d'une suppression, les paquets SlackBuild dont <b>seul ce que vous supprimez a
besoin</b> sont listés en italique, <b>décochés</b>, p. ex. <i>gtest (plus nécessaire, requis
par : 2geom)</i> : cochez-en un pour le supprimer aussi. Silk suit les dépendances des
SlackBuilds (<tt>REQUIRES</tt>) de ce que vous supprimez, directement et à travers d'autres,
et propose les paquets <tt>_SBo</tt> installés dont rien d'autre d'installé n'a besoin et dont
aucun autre programme installé n'utilise les bibliothèques partagées. Les paquets de
Slackware lui-même ne sont jamais proposés. Si vous en cochez un dont un autre paquet listé
a besoin alors que celui-ci reste, Silk le garde et le dit en orange. Limites : Slackware
n'enregistre pas pourquoi un paquet a été installé, donc une dépendance que vous utilisez
aussi vous-même, ou qui ne sert qu'à compiler (de nouveau nécessaire à la prochaine mise à
jour), peut être proposée ; les modules Python ou Perl qu'un script importe ne sont pas vus ;
les dépendances optionnelles (<tt>%README%</tt>) ne sont jamais suivies. C'est pourquoi ils
sont décochés au départ.</li>
<li><b>Arbre des dépendances...</b> (pour les SlackBuilds) montre toutes les dépendances de bas
en haut : chaque paquet après ceux dont il a besoin, ce qui est l'ordre de compilation. Les
manquantes sont cochées : décochez-en une pour l'ignorer. Cochez des installées pour les
<b>recompiler</b> aussi. Faites un clic droit sur un paquet (ou appuyez sur la touche Menu)
pour voir ses informations, comme dans la confirmation.</li>
</ul>
<h2>Un autre outil de paquets au travail</h2>
<p>Avant une recherche de mises à jour, une installation, une mise à jour ou une suppression,
Silk cherche un outil de paquets déjà en cours d'exécution hors de Silk (slackpkg, sbopkg,
slapt-get, slapt-src, installpkg, upgradepkg, removepkg, pkgtool) et un fichier de verrou que
slackpkg aurait laissé dans <tt>/var/lock</tt>. Deux outils qui modifient des paquets en même
temps peuvent rendre la base de données des paquets incohérente, donc Silk les liste et
demande : <b>Annuler</b> (le choix par défaut) ou <b>Exécuter quand même</b>. Les recherches
et les commandes en lecture seule des outils ne comptent pas. Une recherche en arrière-plan
attend et réessaie une heure plus tard. slackpkg ne s'exécute pas tant que son fichier de
verrou existe ; si aucun slackpkg ne tourne, supprimez le fichier en tant que root.</p>
<p>Pendant qu'un gestionnaire de paquets s'exécute, le journal en bas montre sa sortie et
<b>Annuler</b> l'arrête (Silk avertit qu'interrompre une installation peut laisser un paquet
à moitié installé).</p>
<p>Quand slackpkg lui-même fait partie des mises à jour, Silk le met à jour d'abord,
seul, et rafraîchit ses données de paquets avant les autres : un nouveau slackpkg peut
ranger ses données autrement. S'il apporte un nouveau slackpkg.conf (ou slackpkgplus.conf),
ses autres paquets attendent : fusionnez le fichier .new, puis recherchez à nouveau les
mises à jour.</p>
<p>Ensuite Silk vérifie les paquets installés : le journal dit <i>Vérifié : les ...
opérations se sont terminées</i>, ou un message liste ce qui ne s'est pas terminé. Si un noyau
a été mis à jour ou si de nouveaux fichiers de configuration (.new) ont été installés, Silk
vous le dit.</p>
)"},
        {"Informations sur le paquet", R"(
<h2>Informations sur le paquet</h2>
<p>Faites un <b>clic droit</b> sur un paquet installé dans n'importe quelle liste, ou
sélectionnez-le et appuyez sur la touche <b>Menu</b> (Maj + F10). Chaque paquet s'ouvre dans
sa propre fenêtre, qui ne bloque pas la fenêtre principale. Elle montre la version,
l'architecture, la compilation et l'origine du paquet, la date d'installation, la taille, la
série ou catégorie et d'où il a été installé, ainsi que ces onglets :</p>
<ul>
<li><b>Description</b> : les liens peuvent être cliqués.</li>
<li><b>Fichiers</b> : tous les fichiers du paquet ; tapez dans le filtre pour en trouver
un.</li>
<li><b>Script d'installation</b> : le doinst.sh du paquet, quand il en a un.</li>
<li><b>Historique</b> : les versions précédentes, quand chacune a été installée et quand elle
a été mise à jour ou supprimée.</li>
<li><b>Changelog</b> : les entrées du ChangeLog plus récentes que la version installée, les
plus récentes d'abord, avec les correctifs de sécurité marqués ; les liens peuvent être
cliqués. Il apparaît pour une mise à jour, et pour tout paquet ayant des entrées plus
récentes dans son ChangeLog (celui de Slackware, de slackpkg+ ou de SlackBuilds.org, selon
son étiquette de compilation).</li>
<li><b>Requis par</b> : les paquets qui dépendent de celui-ci. Deux sources : ce que les
SlackBuilds et les paquets tiers déclarent (directement ou à travers d'autres) et, marqués
<i>bibliothèque partagée</i>, les paquets installés dont les programmes ou bibliothèques
utilisent les bibliothèques partagées de ce paquet. Les paquets de Slackware lui-même ne
déclarent pas de dépendances, donc pour eux c'est le second type qui compte. Par défaut
seulement les paquets installés (ce sont eux qui sont touchés si vous le supprimez) ;
décochez <i>Seulement les paquets installés</i> pour voir tous ceux déclarés dans les
dépôts.</li>
<li><b>Besoins</b> : dans l'autre sens, ce dont ce paquet a besoin, en deux parties.
<i>Dépendances déclarées</i> : ce que son SlackBuild (REQUIRES) ou son paquet slapt-get
déclare, directement ou à travers d'autres ; celles qui ne sont pas installées sont grisées
(les alternatives de slapt-get, <i>a | b</i>, sont toutes listées, donc l'une d'elles peut
l'être). <i>Bibliothèques partagées</i> : les paquets installés qui fournissent les
bibliothèques que ses programmes et bibliothèques utilisent et, en premier et en orange,
toute bibliothèque que rien ne fournit, avec ce qui réglerait le problème.</li>
</ul>
<p>Dans <b>Requis par</b> et <b>Besoins</b>, faites un clic droit sur un paquet installé (ou
double-cliquez dessus, ou sélectionnez-le et appuyez sur Entrée) pour ouvrir ses informations
dans une nouvelle fenêtre, sur le même onglet, un peu plus bas et à droite. Plusieurs
fenêtres peuvent être ouvertes à la fois, et la fenêtre principale reste utilisable ; un
paquet déjà ouvert est ramené au premier plan. <b>Fermer</b> ou Échap ferme une fenêtre. Une
fenêtre montre les paquets tels qu'ils étaient à son ouverture. Cliquez sur un titre de
colonne pour trier selon elle ; cliquez à nouveau pour inverser l'ordre.</p>
)"},
        {"Journal et progression", R"(
<h2>Le journal en bas</h2>
<ul>
<li>Montre chaque commande (dans la couleur de l'outil) et sa sortie, les notes de Silk en
gris, les avertissements en orange et les erreurs en rouge.</li>
<li>Le texte à côté de la barre de progression montre ce qui s'exécute, y compris la
progression des téléchargements et des compilations.</li>
<li><b>Annuler</b> arrête le gestionnaire de paquets en cours ; <b>Effacer le journal</b> vide
le panneau (le journal d'activité garde tout).</li>
<li><b>Ctrl + molette de la souris</b> sur le journal change la taille de sa police (aussi
dans les Préférences).</li>
<li>Faites glisser la barre entre les listes et le journal pour donner plus de place à l'un
ou à l'autre.</li>
</ul>
)"},
        {"Fichier > Préférences", R"(
<h2>Préférences (F2)</h2>
<ul>
<li><b>Gestionnaires de paquets</b> : cochez ceux à utiliser ; sélectionnez-en un et utilisez
les boutons <b>Haut</b> et <b>Bas</b> pour régler l'ordre dans lequel ils s'exécutent. Les outils non installés sont marqués ; la barre
d'état marque les outils activés qui manquent.</li>
<li><b>Couleurs</b> : la couleur de chaque outil dans les listes et le journal ;
<b>Couleurs par défaut</b> les rétablit.</li>
<li><b>Journal</b> : la taille de police du journal (6 à 24 points).</li>
<li><b>Mode sombre</b> : texte clair sur fond sombre, avec la variante sombre du thème GTK
(quand le thème en a une) et du thème d'icônes, pour que les icônes restent visibles. Les
couleurs par défaut des outils changent avec lui ; les couleurs que vous avez choisies
restent.</li>
<li><b>Langue</b> : la langue de la fenêtre, de ses messages et de la zone de notification :
<b>Langue du système</b> suit la langue du bureau (l'anglais quand Silk n'a pas de traduction
pour elle), ou choisissez Deutsch, English, Español, Français, Italiano ou Português. Elle
s'applique quand Silk redémarre. Ces pages d'aide la suivent aussi ; le mode terminal suit
<tt>LANG</tt>.</li>
<li><b>Zone de notification et connexion</b> : l'icône dans la zone de notification, les
recherches automatiques de mises à jour et le lancement de Silk à la connexion (voir
<i>Zone de notification</i>).</li>
<li><b>Compilation</b> : <b>Tâches de compilation parallèles</b> règle <tt>MAKEFLAGS=-jN</tt>
pour les SlackBuilds que sbopkg et slapt-src compilent (jusqu'à 256 ; la boîte de dialogue
dit combien de processeurs l'ordinateur possède), ici et dans le mode terminal. Décoché, Silk
ne touche pas à MAKEFLAGS. Un MAKEFLAGS défini dans le fichier de configuration propre d'un
outil l'emporte toujours : sbopkg lit <tt>/etc/sbopkg/sbopkg.conf</tt> après
l'environnement.</li>
</ul>
<p>Les outils activés sont numérotés dans cet ordre ; les options <tt>-1</tt> ...
<tt>-4</tt> du mode terminal utilisent ces numéros. Les réglages sont enregistrés dans
<tt>~/.config/silk.conf</tt>.</p>
)"},
        {"Fichier > Configuration des outils", R"(
<h2>Configuration des outils (F3)</h2>
<p>Modifiez les fichiers de configuration des gestionnaires de paquets dans /etc :
slackpkg.conf, mirrors et sa blacklist et, quand slackpkg+ est installé, slackpkgplus.conf
(ses dépôts supplémentaires et leurs priorités) ; sbopkg.conf et sa blacklist ;
slapt-getrc ; slapt-srcrc. Seuls les fichiers des outils activés dans les Préférences sont
listés, dans l'ordre des outils qui y est défini.</p>
<ul>
<li>Choisissez un fichier à gauche (chacun dans la couleur de son outil, telle que réglée dans les Préférences) et modifiez-le
à droite.</li>
<li><b>Enregistrer...</b> montre vos changements (lignes supprimées en rouge, ajoutées en
vert) et tout problème trouvé : aucun ou plusieurs miroirs slackpkg activés, une ligne SOURCE
manquante, une erreur de syntaxe du shell. Rien n'est écrit tant que vous ne répondez pas
Oui.</li>
<li>La version précédente est gardée comme <tt>&lt;file&gt;.silk.bak</tt> ; le fichier
appartient ensuite à root et n'est pas modifiable par les autres utilisateurs.</li>
<li><b>Rétablir</b> abandonne vos changements. <b>Corriger le propriétaire</b> devient actif
quand un fichier n'appartient pas à root ou peut être modifié par d'autres, et corrige cela
sans changer le contenu.</li>
</ul>
)"},
        {"Fichier > Installer des gestionnaires de paquets", R"(
<h2>Installer des gestionnaires de paquets (F4)</h2>
<p>Installe les gestionnaires de paquets avec lesquels Silk travaille qui ne sont pas encore
sur le système.</p>
<ul>
<li><b>slackpkg</b> : le paquet de Slackware lui-même, pour Slackware 15.0 ou -current, est
téléchargé depuis mirrors.slackware.com et installé seulement s'il correspond à la somme de
contrôle intégrée à Silk. Activez ensuite un miroir dans /etc/slackpkg/mirrors (Fichier &gt;
Configuration des outils) et exécutez une fois <tt>slackpkg update gpg</tt> en tant que
root.</li>
<li><b>sbopkg</b> : son paquet de version est téléchargé depuis github.com/sbopkg et installé
seulement s'il correspond à la somme de contrôle intégrée à Silk.</li>
<li><b>slapt-get</b> et <b>slapt-src</b> : compilés et installés avec sbopkg à partir de leurs
SlackBuilds de SlackBuilds.org. slapt-src a besoin de slapt-get, et tous deux ont besoin de
sbopkg, donc en choisir un coche ce dont il a besoin.</li>
<li>Silk liste les étapes et demande avant de commencer. Chaque étape doit réussir avant que
la suivante ne s'exécute. Un gestionnaire installé est activé dans les Préférences.</li>
<li>Un nouveau slapt-get a besoin d'une source de paquets : vérifiez SOURCE= dans
slapt-getrc (Fichier &gt; Configuration des outils).</li>
</ul>
<p>Au premier lancement, Silk propose d'installer slackpkg et sbopkg s'ils manquent.</p>
)"},
        {"Fichier > Vider les caches", R"(
<h2>Vider les caches (F5)</h2>
<p>Les paquets et sources téléchargés, et les répertoires de compilation, ne resservent que
pour réinstaller ou recompiler. La liste montre chacun avec son emplacement et sa taille ;
ceux des outils activés qui contiennent quelque chose sont cochés.</p>
<ul>
<li><b>Vider la sélection</b> demande d'abord, vide et dit combien d'espace a été
libéré.</li>
<li><b>Actualiser les tailles</b> mesure à nouveau.</li>
</ul>
<p>slapt-get et slapt-src utilisent leur propre commande de nettoyage (en gardant leurs listes
de paquets). Pour les paquets compilés de sbopkg dans /tmp, seuls les paquets
<tt>*_SBo</tt> sont supprimés, jamais rien d'autre dans /tmp.</p>
)"},
        {"Fichier > Fichiers de configuration (.new)", R"(
<h2>Fichiers de configuration (.new) (F6)</h2>
<p>Quand un paquet apporte une nouvelle version d'un fichier de configuration que vous avez
modifié, votre fichier est gardé et le nouveau est installé à côté sous le nom
<tt>&lt;file&gt;.new</tt>. Après une telle installation Silk propose de les examiner ; cette
fenêtre les liste à tout moment.</p>
<ul>
<li><b>Afficher les différences</b> (ou double-clic) : vos lignes en rouge, les nouvelles en
vert.</li>
<li><b>Fusionner...</b> : pour chaque changement choisissez <i>Garder les miennes</i>,
<i>Prendre la nouvelle</i> ou <i>Garder les deux</i> ; l'onglet <b>Résultat</b> montre le
fichier fusionné et peut encore être modifié. L'enregistrement garde votre fichier comme
<tt>&lt;file&gt;.orig</tt> et supprime le fichier .new. Les fichiers que seul root peut lire
sont lus avec les privilèges d'administrateur, après avoir demandé.</li>
<li><b>Utiliser le nouveau fichier</b> : la nouvelle version remplace la vôtre (gardée comme
<tt>&lt;file&gt;.orig</tt>).</li>
<li><b>Supprimer le nouveau fichier</b> : garder le vôtre et abandonner le nouveau.</li>
</ul>
<p>Les fichiers que vous laissez de côté restent en attente. Comme avec slackpkg, les
fichiers de comptes (passwd, shadow, group, gshadow) et la configuration réseau ne sont
jamais proposés.</p>
<p>Avant d'utiliser ou de supprimer la nouvelle version des réglages d'un gestionnaire de
paquets (slackpkg.conf, mirrors, slackpkgplus.conf, les blacklists, sbopkg.conf,
slapt-getrc, slapt-srcrc), Silk avertit : un nouveau fichier mirrors n'a généralement
aucun miroir activé, et slackpkg 16 ne s'exécute pas avec un slackpkg.conf périmé.
<b>Fusionner...</b> garde vos réglages.</p>
)"},
        {"Fichier > Bibliothèques manquantes", R"(
<h2>Bibliothèques manquantes (F7)</h2>
<p>Liste les programmes et bibliothèques installés qui ont besoin d'une bibliothèque partagée
que rien sur le système ne fournit, et qui donc ne démarrent pas ou ne se chargent pas. Cela
arrive quand une bibliothèque passe à une nouvelle version (les programmes compilés avec
l'ancienne doivent être recompilés) ou quand un paquet est supprimé. Les paquets de Slackware
lui-même n'enregistrent pas leurs dépendances ; cette vérification trouve celles qui
manquent à partir des programmes eux-mêmes.</p>
<p><b>Que faire</b> dit comment régler chacune :</p>
<ul>
<li><b>installer</b> un paquet : un paquet de Slackware non installé contient la bibliothèque
(d'après les listes de fichiers de slackpkg, téléchargées par <tt>slackpkg update</tt>) ;</li>
<li><b>mettre à jour ou réinstaller</b> un paquet : il est installé, mais dans une version
sans la bibliothèque ;</li>
<li><b>recompiler</b> le paquet : une version plus récente de la bibliothèque est installée ;
recompilez-le, p. ex. depuis l'onglet Rechercher ou l'arbre des dépendances ;</li>
<li><b>pas dans Slackware</b> : elle peut venir d'un SlackBuild.</li>
</ul>
<p>Les greffons et modules (fichiers hors des répertoires de programmes et de bibliothèques)
n'échouent que lorsqu'ils sont utilisés, et les programmes empaquetés dans <tt>/opt</tt> en
ont souvent pour des fonctions optionnelles ; ils sont masqués sauf si <b>Afficher les
greffons et modules</b> est coché. Cliquez sur un titre de colonne pour trier selon elle ;
cliquez à nouveau pour inverser l'ordre. Faites un clic droit sur un paquet (ou
double-cliquez dessus, ou sélectionnez-le et appuyez sur Entrée) pour ouvrir ses
informations. La fenêtre ne bloque pas la fenêtre principale.</p>
<p>Après chaque installation, mise à jour ou suppression, Silk fait cette vérification de
lui-même et avertit dans le journal des programmes et bibliothèques qui ont besoin d'une
bibliothèque manquante. La même analyse dit quels paquets installés utilisent les
bibliothèques de chaque paquet et de quels paquets viennent les bibliothèques de chacun : les onglets <b>Requis par</b> et <b>Besoins</b> des informations sur le paquet et l'avertissement avant une suppression en viennent. Dans le terminal,
<tt>silk libs</tt> fait cette vérification, et <tt>silk r</tt> avertit et demande avant de
supprimer un paquet dont les bibliothèques sont utilisées. Seules les bibliothèques partagées
sont vérifiées : les programmes que les scripts appellent, les modules Perl ou Python et les
fichiers de données ne le sont pas.</p>
)"},
        {"Menu Aide", R"(
<h2>Aide</h2>
<ul>
<li><b>Utiliser Silk</b> (F1) : cette aide.</li>
<li><b>À propos de Silk</b> : version, les gestionnaires de paquets trouvés et les versions
avec lesquelles Silk a été testé, remerciements et licence.</li>
</ul>
<p>Si un gestionnaire de paquets a une autre version que celle avec laquelle Silk a été
testé, le journal le dit au lancement de Silk : sa sortie a pu changer.</p>
)"},
        {"Zone de notification", R"(
<h2>Zone de notification</h2>
<p>Avec <b>Afficher une icône dans la zone de notification</b> (Préférences), Silk garde une
icône dans la zone de notification du bureau (KDE Plasma, XFCE) : le logo tant qu'il n'y a
pas de mises à jour, le logo avec un smoking rouge quand la liste des Mises à jour en
contient.</p>
<ul>
<li>Son menu dit combien il y a de mises à jour et combien sont des correctifs de sécurité
(ou qu'une recherche est en cours ou a échoué),
et propose <b>Ouvrir Silk</b>, <b>Chercher des mises à jour</b> (en arrière-plan : la fenêtre
ne s'ouvre pas) et <b>Quitter</b>.</li>
<li>Fermer la fenêtre principale ne fait que la masquer ; Silk continue dans la zone de
notification. <b>Quitter</b> dans le menu de la zone de notification, ou Fichier &gt; Quitter
(Ctrl+Q), le termine.</li>
<li><b>Chercher les mises à jour automatiquement, toutes les N heures</b> (1 à 40) : Silk
actualise les données des dépôts et liste les mises à jour de chaque outil activé, comme
<b>Chercher des mises à jour</b>, sans ouvrir la fenêtre. Il compte depuis la dernière
recherche, aussi après un redémarrage, et attend deux minutes après le lancement de Silk. Il
saute un tour pendant que Silk est occupé ou tant que vous avez coché des lignes dans la
liste des Mises à jour.</li>
<li>Les recherches en arrière-plan ne demandent pas de mot de passe : polkit permet à
l'utilisateur devant l'ordinateur de lancer un assistant réduit qui peut seulement
actualiser les listes de paquets et lister les mises à jour, jamais installer, supprimer ni
modifier des fichiers. Il faut pour cela que Silk soit installé dans /usr avec sa politique
polkit ; sinon le journal dit pourquoi la recherche ne peut pas s'exécuter. Installer ou
mettre à jour demande toujours le mot de passe.</li>
<li><b>Lancer Silk à la connexion</b> ajoute Silk au démarrage automatique du bureau
(<tt>~/.config/autostart/silk.desktop</tt>). Avec l'icône dans la zone de notification, Silk
démarre dans la zone de notification ; sans elle, la fenêtre principale s'ouvre.</li>
<li>Là où le bureau n'a pas de zone de notification, l'option est grisée.</li>
<li>Un seul Silk s'exécute à la fois : relancer Silk (depuis le menu, par exemple) fait
apparaître la fenêtre du Silk en cours, qu'il soit dans la zone de notification, réduit ou
derrière d'autres fenêtres, et le nouveau quitte. Lancé à la connexion alors qu'un autre
Silk tourne, il quitte sans rien dire.</li>
</ul>
)"},
        {"Mode terminal", R"(
<h2>Mode terminal</h2>
<p>Avec des arguments, Silk fonctionne uniquement dans le terminal :
<tt>silk command [options] [programs]</tt>. Les outils s'exécutent dans le terminal (via
sudo quand vous n'êtes pas root), donc on peut répondre à leurs propres questions comme
d'habitude.</p>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><tt>u</tt>, <tt>update</tt></td><td>actualiser les listes de paquets et mettre à jour le système</td></tr>
<tr><td><tt>s</tt>, <tt>search</tt></td><td>rechercher des paquets et des SlackBuilds</td></tr>
<tr><td><tt>b</tt>, <tt>build</tt></td><td>télécharger des paquets / compiler des SlackBuilds</td></tr>
<tr><td><tt>i</tt>, <tt>install</tt></td><td>installer des paquets / compiler et installer des SlackBuilds</td></tr>
<tr><td><tt>c</tt>, <tt>clean</tt></td><td>vider les caches (montre leur taille et demande)</td></tr>
<tr><td><tt>r</tt>, <tt>remove</tt></td><td>supprimer des paquets avec removepkg, une fois ; avec
<tt>-[1-4]</tt>, au moyen de ces outils</td></tr>
<tr><td><tt>l</tt>, <tt>list</tt></td><td>lister des paquets</td></tr>
<tr><td><tt>info</tt></td><td>détails de paquets installés (sans root)</td></tr>
<tr><td><tt>libs</tt></td><td>programmes et bibliothèques qui ont besoin d'une bibliothèque partagée manquante, et
ce qui réglerait le problème (sans root ; <tt>-p</tt> aussi les greffons)</td></tr>
<tr><td><tt>changelog</tt></td><td>les entrées du ChangeLog plus récentes que la version installée,
en marquant les correctifs de sécurité (sans root ; d'après la dernière actualisation des outils)</td></tr>
</table>
<p>Options : <tt>-y</tt> ne pas demander ; <tt>--force</tt> s'exécuter même quand un autre
outil de paquets est au travail (sinon Silk le liste et s'arrête) ; <tt>-1</tt> ... <tt>-4</tt> quels outils exécuter et dans
quel ordre (p. ex. <tt>silk u -31</tt>) ; <tt>-f</tt> ou <tt>--files</tt> avec info, lister aussi
les fichiers ; <tt>-p</tt> ou <tt>--plugins</tt> avec libs, aussi les greffons et modules ;
<tt>-h</tt> ou <tt>--help</tt> montre tout cela et la numérotation actuelle des outils ;
<tt>--version</tt> montre la version.</p>
<p><tt>remove</tt> liste aussi les paquets SlackBuild dont seuls les paquets supprimés avaient
besoin (comme la fenêtre) et la commande pour les supprimer ; ils restent installés.</p>
<p>Avant <tt>update</tt>, <tt>install</tt> et <tt>build</tt>, Silk vérifie l'espace disque
libre comme la fenêtre et demande s'il faut commencer quand il est faible ; <tt>-y</tt> ou
<tt>--force</tt> commencent après l'avertissement, et sans terminal pour demander il
s'arrête.</p>
<p>Paquets retenus : <tt>update</tt> écarte de la mise à jour de sbopkg les paquets retenus
dans la liste propre de Silk. slackpkg, slapt-get et slapt-src y mettent à jour tout ce
qu'ils proposent (Silk le dit quand des paquets sont retenus) ; slackpkg, slapt-get et sbopkg
suivent leurs propres listes, que <b>Retenir la sélection</b> remplit aussi.</p>
)"},
        {"Journal d'activité et problèmes", R"(
<h2>Journal d'activité</h2>
<p>Silk enregistre ce qu'il fait dans <tt>~/.local/state/silk/silk.log</tt> : les versions du
système et des outils au lancement, vos actions et réponses, chaque commande, sa sortie et
son code de sortie, et les vérifications ensuite. Vous seul pouvez le lire. Quand il dépasse
4 Mo, il est renommé <tt>silk.log.1</tt> (jusqu'à <tt>.5</tt> ; le plus ancien est
supprimé).</p>
<p><b>Si quelque chose tourne mal</b>, notez à peu près quand c'est arrivé : le journal montre
exactement ce qui a été fait et ce que les outils ont répondu. Lancez Silk avec votre
utilisateur habituel (pas en tant que root), pour que le journal soit celui de votre
répertoire personnel.</p>
)"},
    };
    return topics;
}

} // namespace silk
