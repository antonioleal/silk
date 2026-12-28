// The help text in German: a translation of helptext.cpp, topic by topic.
// Keep it in step with the English text.
#include "helptext.h"

namespace silk {

const std::vector<HelpTopic>& helpTopicsDe() {
    static const std::vector<HelpTopic> topics = {
        {"Überblick", R"(
<h2>Silk benutzen</h2>
<p>Silk ist eine Oberfläche für die Slackware-Paketverwaltungen <b>slapt-get</b>,
<b>slapt-src</b>, <b>sbopkg</b> und <b>slackpkg</b>. Es führt die aktivierten für Sie aus,
zeigt ihre Ergebnisse in Listen und lässt Sie anhaken, was aktualisiert, installiert oder
entfernt werden soll.</p>
<ul>
<li>Ohne Argumente gestartet, öffnet Silk dieses Fenster. Mit Argumenten
(<tt>silk u</tt>, <tt>silk s name</tt> ...) arbeitet es nur im Terminal; siehe
<i>Terminalmodus</i>.</li>
<li>Das Fenster läuft unter Ihrem Benutzer. Wenn zum ersten Mal eine Paketverwaltung laufen
muss, fragt Silk einmal nach dem Administratorpasswort und startet einen kleinen Helfer,
der als root läuft und nur eine feste Reihe von Aktionen annimmt.</li>
<li>Nach jeder Installation, Aktualisierung oder Entfernung prüft Silk selbst die
installierten Pakete und meldet, wenn etwas nicht abgeschlossen wurde.</li>
<li>Alles, was Silk tut, wird im Aktivitätsprotokoll festgehalten; siehe
<i>Aktivitätsprotokoll und Probleme</i>.</li>
</ul>
<p>Wählen Sie links ein Thema.</p>
)"},
        {"Registerkarte Slackware", R"(
<h2>Slackware</h2>
<p>Alle Pakete der Slackware-Version: die Hauptserien, <i>extra</i>,
<i>pasture</i> und <i>testing</i>, mit der neuesten Version aus <i>patches</i>.</p>
<ul>
<li><b>Serie</b>: nur eine Serie zeigen.</li>
<li><b>Nur nicht installierte Pakete</b> (standardmäßig angehakt): ausblenden, was installiert
und aktuell ist. Entfernen Sie den Haken, um die ganze Version zu sehen.</li>
<li><b>Filter</b>: nur Namen oder Beschreibungen zeigen, die den Text enthalten.</li>
<li>Die Spalte Status sagt <i>nicht installiert</i>, <i>installiert</i> oder <i>ältere Version
installiert</i>.</li>
<li><b>Ausgewählte installieren</b> verwendet slackpkg oder slapt-get, je nachdem, welches
unter den aktivierten Werkzeugen zuerst kommt; der Hinweis über der Liste sagt, welches. Ein
Paket, das in der gelisteten Version installiert ist, wird neu installiert (entfernen Sie
den Haken bei <b>Nur nicht installierte Pakete</b>, um es zu sehen).</li>
<li><b>Ausgewählte zurückhalten</b> und <b>Zurückgehalten...</b>: Pakete von der
Aktualisierung zurückhalten, wie in der <i>Registerkarte Aktualisierungen</i>. Ein Paket wird
in Silks Liste und sowohl in slackpkgs <tt>blacklist</tt> als auch in slapt-gets
<tt>EXCLUDE=</tt> (soweit aktiviert) zurückgehalten, egal welches es installiert.</li>
</ul>
<p>Die Liste stammt aus den Paketlisten, die slackpkg (oder slapt-get) herunterlädt. Wenn die
Registerkarte meldet, dass sie nicht gefunden wurde, suchen Sie einmal nach
Aktualisierungen, während eines davon aktiviert ist.</p>
)"},
        {"Registerkarte Aktualisierungen", R"(
<h2>Aktualisierungen</h2>
<p>Silk öffnet mit dieser Registerkarte.</p>
<ul>
<li><b>Nach Aktualisierungen suchen</b> fragt jede aktivierte Paketverwaltung, in der in den
Einstellungen festgelegten Reihenfolge, welche installierten Pakete neuere Versionen haben.</li>
<li><b>Zuerst die Repository-Daten aktualisieren</b>: vor der Suche die Paketlisten der
Werkzeuge herunterladen (empfohlen; entfernen Sie den Haken, um schnell mit den vorhandenen
Listen zu suchen).</li>
<li>Rechts in der Statusleiste: <b>Daten aktualisiert vor 2 Stunden</b> (die älteste Aktualisierung der aktivierten Werkzeuge),
oder <b>Spiegelstatus: 1 Warnung</b> in Bernstein. Halten Sie die Maus darüber, um für jedes
Werkzeug den Spiegel zu sehen, wann seine Daten aktualisiert wurden und das Datum seines
neuesten ChangeLog-Eintrags, sowie die Warnungen: ein Spiegel, den eine Aktualisierung nicht
erreichen konnte, Daten, die 7 Tage oder länger nicht aktualisiert wurden, oder ein
Slackware-Spiegel, der hinterherhinkt (sein neuester ChangeLog-Eintrag ist älter als der
einer anderen Quelle derselben Version, z. B. der OFFICIAL-Quelle von slapt-get, obwohl er
mehr als einen Tag später aktualisiert wurde). Klicken Sie darauf, um dasselbe ins Protokoll zu schreiben. Die Warnungen kommen nach jeder Suche auch ins Protokoll.
Silk kontaktiert dafür keinen Server: es liest, was die Werkzeuge heruntergeladen haben.
sbopkg behält die Dateizeiten des Servers, daher ist seine Aktualisierungszeit erst bekannt,
wenn Silk es aktualisiert hat.</li>
<li>Jede Zeile ist eine Aktualisierung, die ein Werkzeug anbietet, in der Farbe des
Werkzeugs. Dasselbe Paket kann zweimal erscheinen, wenn zwei Werkzeuge es anbieten;
aktualisieren Sie es mit einem davon, und die andere Zeile verschwindet.</li>
<li>Haken Sie die gewünschten an und drücken Sie <b>Ausgewählte aktualisieren</b>. Silk
fragt vorher; siehe <i>Installieren, aktualisieren, entfernen</i>.</li>
<li>Ein kleines gelbes Dreieck mit einem Ausrufezeichen zwischen Kästchen und Name:
das ChangeLog des Pakets kennzeichnet eine Änderung
seit der installierten Version als Sicherheitskorrektur (<tt>(* Security fix *)</tt>). Die
Zahl über der Liste sagt, wie viele es gibt. Klicken Sie mit der rechten Maustaste auf die
Zeile, um die Änderungen in der Registerkarte <b>Changelog</b> zu lesen (siehe
<i>Paketinformationen</i>).</li>
<li><b>Ausgewählte zurückhalten</b> hält die angehakten Pakete zurück: Silk nimmt sie in
seine eigene Liste auf (<tt>~/.config/silk-held</tt>) und bietet sie nicht mehr an und
aktualisiert sie nicht mehr, egal mit welchem Werkzeug, slapt-src eingeschlossen. Eine Zeile
von slackpkg, slapt-get oder sbopkg kommt außerdem in die eigene Liste dieses Werkzeugs
(slackpkgs <tt>/etc/slackpkg/blacklist</tt>, slapt-gets <tt>EXCLUDE=</tt> in
<tt>slapt-getrc</tt>, sbopkgs <tt>/etc/sbopkg/blacklist</tt>), damit das Werkzeug sie auch
im Terminal auslässt. <b>Zurückgehalten...</b> listet die zurückgehaltenen Pakete und wo
jedes zurückgehalten wird; haken Sie die freizugebenden an (aus allen Listen) und suchen
Sie erneut nach Aktualisierungen, um sie zu sehen. Muster in den Listen der Werkzeuge
(z. B. <tt>kernel-.*</tt>) werden in <i>Datei &gt; Werkzeugkonfiguration</i> bearbeitet.
Beide Schaltflächen gibt es auch in den Registerkarten <i>Slackware</i>, <i>Suchen &amp;
Installieren</i> und <i>Installiert</i>.</li>
</ul>
<p>Die ChangeLogs sind die, die die Werkzeuge beim Aktualisieren herunterladen: das von
slackpkg (und den Repositories von slackpkg+), das von slapt-get und das von sbopkg.
slapt-src behält keines, daher haben seine Aktualisierungen kein Changelog. Das ChangeLog von
SlackBuilds.org kennzeichnet keine Sicherheitskorrekturen, daher werden die
Aktualisierungen von sbopkg nie gekennzeichnet.</p>
<p>Die Spalte <b>Serie / Kategorie</b> zeigt die Slackware-Serie (a, ap, kde, ...) der
Pakete von Slackware selbst und die SlackBuilds.org-Kategorie (audio, games, system, ...)
der SlackBuilds: die Zeilen von sbopkg und slapt-src sowie installierte Pakete, die von
einem SBo-Skript gebaut wurden (Build-Tag <tt>_SBo</tt>). Die Kategorien stammen aus den
Kopien des Repositorys von sbopkg und slapt-src. Andere Pakete haben keines von beiden. Die
Registerkarten Suchen &amp; Installieren und Installiert haben dieselbe Spalte.</p>
<p>Die Spalte <b>Beschreibung</b> zeigt die Kurzbeschreibung des Pakets, wie in den
Registerkarten Slackware und Suchen &amp; Installieren. Ein Paket, das neu ist statt einer
Aktualisierung (die neuen Pakete von slackpkg), hat eine leere Spalte <b>Installiert</b>.</p>
)"},
        {"Registerkarte Suchen & Installieren", R"(
<h2>Suchen &amp; Installieren</h2>
<ul>
<li>Geben Sie einen Namen ein (Buchstaben, Ziffern und <tt>. _ + -</tt>) und drücken Sie
<b>Enter</b> oder <b>Suchen</b>. Alle aktivierten Paketverwaltungen werden durchsucht.</li>
<li>Die Zeilen zeigen das Werkzeug, die angebotene Version, die installierte Version (falls
vorhanden) und eine Beschreibung. Bei SlackBuilds wird die angebotene Version vollständig
angegeben, mit Architektur, Build und Tag (z. B. <tt>1.5.5-x86_64-1_SBo</tt>), wie die
installierte, damit sich beide vergleichen lassen.</li>
<li>Haken Sie Pakete an und drücken Sie <b>Ausgewählte installieren</b>. In früheren Suchen
angehakte Pakete bleiben angehakt in der Liste, sodass eine Installation mehrere Suchen
zusammenfassen kann. Ein bereits
installiertes Paket wird aktualisiert, wenn eine neuere Version angeboten wird; eines von
slackpkg oder slapt-get, das in derselben Version installiert ist, wird neu installiert
(<tt>slackpkg reinstall</tt>, <tt>slapt-get --install --reinstall</tt>).</li>
<li><b>Ausgewählte zurückhalten</b> und <b>Zurückgehalten...</b>: Pakete von der
Aktualisierung zurückhalten, wie in der <i>Registerkarte Aktualisierungen</i>.</li>
</ul>
<p>Ein Paket von SlackBuilds.org lässt sich meist mit slapt-src oder mit sbopkg bauen: die
Spalte Werkzeug sagt, welche Zeile welche ist.</p>
)"},
        {"Registerkarte Installiert", R"(
<h2>Installiert</h2>
<ul>
<li>Alle installierten Pakete, mit Version, Herkunft (Slackware, SlackBuilds.org, ...),
Serie oder Kategorie (siehe <i>Registerkarte Aktualisierungen</i>) und Beschreibung. Die
Beschreibung ist die, die das Paket selbst mitbringt, daher haben auch Ihre eigenen Builds
ihre.</li>
<li><b>Serie</b>: nur eine Slackware-Serie zeigen. <b>Kategorie</b>: nur eine
SlackBuilds.org-Kategorie zeigen, oder <i>(andere)</i>: die Pakete, die weder Serie noch
Kategorie haben, wie Pakete von Drittanbietern und Ihre eigenen Builds. Wird in einem davon
ein Wert gewählt, steht das andere wieder auf <i>Alle</i>.</li>
<li><b>Filter</b>: geben Sie einen Teil eines Namens, einer Beschreibung, Herkunft, Serie oder
Kategorie ein (z. B. <tt>kde</tt>, <tt>games</tt>, <tt>editor</tt>).</li>
<li><b>Neu laden</b>: die Liste erneut lesen (Silk tut das auch nach jeder Änderung).</li>
<li>Haken Sie Pakete an und drücken Sie <b>Ausgewählte entfernen</b>. Silk warnt, wenn andere
installierte Pakete brauchen, was Sie entfernen.</li>
<li><b>Ausgewählte zurückhalten</b> und <b>Zurückgehalten...</b>: Pakete von der
Aktualisierung zurückhalten, wie in der <i>Registerkarte Aktualisierungen</i>. Installierte
Pakete werden in Silks eigener Liste zurückgehalten, egal welches Werkzeug sie installiert
hat.</li>
</ul>
)"},
        {"Listen: Maus und Tasten", R"(
<h2>Mit den Listen arbeiten</h2>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><b>Auf ein Kästchen klicken</b></td><td>den Haken beim Paket setzen oder entfernen</td></tr>
<tr><td><b>Doppelklick auf eine Zeile</b></td><td>ihren Haken setzen oder entfernen (in den
Listen des Hauptfensters; in den Listen der Fenster Paketinformationen und Fehlende
Bibliotheken öffnet er die Informationen des Pakets)</td></tr>
<tr><td><b>Leertaste</b> oder <b>Enter</b></td><td>die ausgewählten Zeilen anhaken (mehrere
auswählen mit Umschalt + Pfeiltasten oder Umschalt + Klick); sind schon alle angehakt, die
Haken entfernen</td></tr>
<tr><td><b>Umschalt + Klick</b></td><td>jede Zeile von der zuletzt angeklickten bis zu dieser
anhaken (oder die Haken entfernen)</td></tr>
<tr><td><b>Rechtsklick auf ein Paket</b>, oder die <b>Menü</b>-Taste (Umschalt + F10)</td><td>seine
Informationen öffnen (siehe <i>Paketinformationen</i>); das geht in jeder Paketliste</td></tr>
<tr><td><b>Auf einen Spaltentitel klicken</b></td><td>nach dieser Spalte sortieren; erneut
klicken kehrt die Reihenfolge um</td></tr>
<tr><td><b>Alle auswählen / Keine auswählen</b></td><td>jede Zeile anhaken, die die Filter
zeigen, oder bei jeder angehakten Zeile den Haken entfernen</td></tr>
<tr><td><b>Strg + A</b></td><td>jede Zeile anhaken, die die Filter zeigen, wie <b>Alle auswählen</b>, und
sie markieren (die Leertaste entfernt dann alle Haken)</td></tr>
<tr><td><b>Strg + Umschalt + A</b></td><td>bei jeder angehakten Zeile den Haken entfernen, wie
<b>Keine auswählen</b></td></tr>
<tr><td><b>Alt + 1</b> ... <b>Alt + 4</b></td><td>die Registerkarte Slackware,
Aktualisierungen, Suchen &amp; Installieren oder Installiert zeigen</td></tr>
</table>
<p>Ein angehaktes Paket bleibt immer in der Liste, egal welcher Filter, welche Serie oder
Kategorie oder welche Suche: haken Sie Pakete an, ändern Sie den Filter (oder suchen Sie
erneut), haken Sie weitere an und bearbeiten Sie alle auf einmal. Ein Paket, bei dem Sie
den Haken entfernen und das die Filter ausblenden würden, bleibt sichtbar, bis sie sich
ändern.</p>
<p>Die Farben der Zeilen zeigen, welche Paketverwaltung sie angeboten hat; sie werden in den
Einstellungen festgelegt.</p>
)"},
        {"Installieren, aktualisieren, entfernen", R"(
<h2>Vor und nach einer Änderung</h2>
<p>Ein Druck auf <b>Installieren</b>, <b>Aktualisieren</b> oder <b>Ausgewählte entfernen</b>
öffnet eine Bestätigung mit der Liste der Pakete. Nichts geschieht, bevor Sie mit
<b>Ja</b> antworten. Klicken Sie mit der rechten Maustaste auf ein Paket der Liste (oder
drücken Sie die Menü-Taste), um seine Informationen zu sehen; dieses Fenster bleibt im
Vordergrund, bis Sie es schließen.</p>
<p>Davor prüft Silk den freien Speicherplatz dort, wo die Werkzeuge schreiben werden: ihre
Download-Verzeichnisse, die Build-Verzeichnisse der SlackBuilds (sbopkgs <tt>TMP</tt>,
z. B. <tt>/tmp/SBo</tt>, und slapt-srcs <tt>BUILDDIR</tt>), die Quellen und gebauten Pakete
von sbopkg sowie <tt>/</tt>, wo Pakete installiert werden. Hat ein Dateisystem weniger als
5 GB frei und werden darauf SlackBuilds gebaut, oder sonst weniger als 1 GB, sagt Silk
welches und fragt: <b>Abbrechen</b> (geben Sie etwas Platz frei, z. B. mit <i>Datei &gt;
Caches leeren</i>) oder <b>Trotzdem starten</b> (in Ordnung, wenn die Pakete klein sind).</p>
<ul>
<li><i>Pakete in Kursivschrift</i> fügen die Werkzeuge hinzu: Abhängigkeiten, die ebenfalls
installiert oder gebaut werden, oder andere Pakete, die slapt-get dabei aktualisiert. Silk
findet sie, indem es zuerst die Werkzeuge fragt (slapt-get und slapt-src) oder die
SlackBuild-Anforderungen selbst liest (sbopkg, das sich nicht um Abhängigkeiten
kümmert).</li>
<li>Warnungen in Orange: Pakete, die slapt-get wegen Konflikten <b>entfernen</b> würde,
von den Werkzeugen gemeldete Probleme und, beim Entfernen, installierte Pakete, die
brauchen, was Sie entfernen: die, die es angeben (SlackBuilds, slapt-get-Pakete), und die,
deren Programme oder Bibliotheken seine Bibliotheken verwenden, was auch die Pakete von
Slackware selbst abdeckt. Eine Bibliothek, die ein anderes installiertes Paket ebenfalls
bereitstellt, zählt nicht.</li>
<li>Fehlende SlackBuild-Abhängigkeiten (sbopkg, slapt-src) haben ein Kästchen und sind
angehakt: entfernen Sie den Haken, um eine zu <b>überspringen</b>, z. B. wenn ein anderes
Paket schon bereitstellt, was sie liefert (<tt>nodejs24-bin</tt> statt <tt>nodejs22</tt>).
Silk zeigt in Orange, was nicht gebaut wird; der Build kann ohne es fehlschlagen. slapt-src
wird dann angewiesen, nicht nach Abhängigkeiten zu suchen (<tt>-n</tt>), und Silk gibt ihm
die noch angehakten.</li>
<li>SlackBuilds (sbopkg, slapt-src) werden in <b>Abhängigkeitsreihenfolge</b> gelistet und
gebaut: jedes nach den Paketen, die es unter den zu bauenden braucht, auch über andere
(braucht A B und B braucht C und D, baut die Auswahl von A, B, C und D C, D, B, A). Pakete,
die nicht voneinander abhängen, behalten die Reihenfolge der Liste.</li>
<li>Beim Entfernen werden SlackBuild-Pakete, die <b>nur das Entfernte braucht</b>, kursiv
und <b>ohne Haken</b> gelistet, z. B. <i>gtest (nicht mehr benötigt, benötigt von: 2geom)</i>:
haken Sie eines an, um es ebenfalls zu entfernen. Silk folgt den SlackBuild-Anforderungen
(<tt>REQUIRES</tt>) des Entfernten, direkt und über andere, und bietet die installierten
<tt>_SBo</tt>-Pakete an, die nichts anderes Installiertes braucht und deren Bibliotheken kein
anderes installiertes Programm verwendet. Die Pakete von Slackware selbst werden nie
angeboten. Haken Sie eines an, das ein anderes gelistetes Paket braucht, während dieses
bleibt, behält Silk es und sagt das in Orange. Grenzen: Slackware zeichnet nicht auf, warum
ein Paket installiert wurde, daher kann eine Abhängigkeit angeboten werden, die Sie auch
selbst verwenden oder die nur zum Bauen gebraucht wird (beim nächsten Update wieder
gebraucht); Python- oder Perl-Module, die ein Skript importiert, werden nicht erkannt;
optionalen Abhängigkeiten (<tt>%README%</tt>) wird nie gefolgt. Deshalb sind sie anfangs
ohne Haken.</li>
<li><b>Abhängigkeitsbaum...</b> (für SlackBuilds) zeigt alle Abhängigkeiten von unten nach
oben: jedes Paket nach denen, die es braucht, was die Build-Reihenfolge ist. Fehlende sind
angehakt: entfernen Sie den Haken, um eine zu überspringen. Haken Sie installierte an, um
sie ebenfalls <b>neu zu bauen</b>. Klicken Sie mit der rechten Maustaste auf ein Paket (oder
drücken Sie die Menü-Taste), um seine Informationen zu sehen, wie in der Bestätigung.</li>
</ul>
<h2>Ein anderes Paketwerkzeug ist am Werk</h2>
<p>Vor einer Suche nach Aktualisierungen, einer Installation, einer Aktualisierung oder einer
Entfernung sucht Silk nach einem Paketwerkzeug, das bereits außerhalb von Silk läuft
(slackpkg, sbopkg, slapt-get, slapt-src, installpkg, upgradepkg, removepkg, pkgtool), und nach
einer Sperrdatei, die slackpkg in <tt>/var/lock</tt> zurückgelassen hat. Zwei Werkzeuge, die
gleichzeitig Pakete ändern, können die Paketdatenbank inkonsistent machen, daher listet Silk
sie auf und fragt: <b>Abbrechen</b> (die Vorgabe) oder <b>Trotzdem ausführen</b>. Suchen und
nur lesende Befehle der Werkzeuge zählen nicht. Eine Suche im Hintergrund wartet und
versucht es eine Stunde später erneut. slackpkg läuft nicht, solange seine Sperrdatei
existiert; läuft kein slackpkg, löschen Sie die Datei als root.</p>
<p>Während eine Paketverwaltung läuft, zeigt das Protokoll unten ihre Ausgabe, und
<b>Abbrechen</b> stoppt sie (Silk warnt, dass das Unterbrechen einer Installation ein Paket
halb installiert zurücklassen kann).</p>
<p>Ist slackpkg selbst unter den Aktualisierungen, aktualisiert Silk es zuerst, allein,
und frischt seine Paketdaten vor den übrigen auf: ein neues slackpkg kann seine Daten
anders ablegen. Bringt es eine neue slackpkg.conf (oder slackpkgplus.conf) mit, warten
seine übrigen Pakete: führen Sie die .new-Datei zusammen und suchen Sie dann erneut nach
Aktualisierungen.</p>
<p>Danach prüft Silk die installierten Pakete: das Protokoll sagt <i>Geprüft: alle ...
Vorgänge wurden abgeschlossen</i>, oder eine Meldung listet, was nicht abgeschlossen wurde.
Wurde ein Kernel aktualisiert oder wurden neue Konfigurationsdateien (.new) installiert,
sagt Silk es Ihnen.</p>
)"},
        {"Paketinformationen", R"(
<h2>Paketinformationen</h2>
<p>Klicken Sie mit der <b>rechten Maustaste</b> auf ein installiertes Paket in einer
beliebigen Liste, oder wählen Sie es aus und drücken Sie die <b>Menü</b>-Taste (Umschalt +
F10). Jedes Paket öffnet sich in einem eigenen Fenster, das das Hauptfenster nicht
blockiert. Es zeigt Version, Architektur, Build und Herkunft des Pakets, Installationsdatum,
Größe, Serie oder Kategorie und woher es installiert wurde, sowie diese
Registerkarten:</p>
<ul>
<li><b>Beschreibung</b>: Links können angeklickt werden.</li>
<li><b>Dateien</b>: jede Datei des Pakets; tippen Sie in den Filter, um eine zu finden.</li>
<li><b>Installationsskript</b>: das doinst.sh des Pakets, wenn es eines hat.</li>
<li><b>Verlauf</b>: frühere Versionen, wann jede installiert wurde und wann sie aktualisiert
oder entfernt wurde.</li>
<li><b>Changelog</b>: die ChangeLog-Einträge, die neuer sind als die installierte Version,
die neuesten zuerst, mit gekennzeichneten Sicherheitskorrekturen; Links können angeklickt
werden. Sie erscheint bei einer Aktualisierung und bei jedem Paket mit neueren Einträgen
in seinem ChangeLog (dem von Slackware, slackpkg+ oder SlackBuilds.org, nach seinem
Build-Tag).</li>
<li><b>Benötigt von</b>: die Pakete, die von diesem abhängen. Zwei Quellen: was SlackBuilds
und Pakete von Drittanbietern angeben (direkt oder über andere) und, als
<i>Bibliothek</i> gekennzeichnet, die installierten Pakete, deren Programme oder
Bibliotheken die Bibliotheken dieses Pakets verwenden. Die Pakete von Slackware selbst
geben keine Abhängigkeiten an, daher zählt für sie die zweite Art. Standardmäßig nur
installierte Pakete (die sind betroffen, wenn Sie es entfernen); entfernen Sie den Haken bei
<i>Nur installierte Pakete</i>, um alle angegebenen in den Repositories zu sehen.</li>
<li><b>Braucht</b>: umgekehrt, was dieses Paket braucht, in zwei Teilen.
<i>Deklarierte Abhängigkeiten</i>: was sein SlackBuild (REQUIRES) oder slapt-get-Paket
angibt, direkt oder über andere; nicht installierte sind grau (die Alternativen von
slapt-get, <i>a | b</i>, werden alle gelistet, daher kann eine davon installiert sein).
<i>Bibliotheken</i>: die installierten Pakete, die die Bibliotheken bereitstellen, die
seine Programme und Bibliotheken verwenden, und, zuerst und in Orange, jede Bibliothek, die
nichts bereitstellt, mit dem, was das beheben würde.</li>
</ul>
<p>Klicken Sie in <b>Benötigt von</b> und <b>Braucht</b> mit der rechten Maustaste auf ein
installiertes Paket (oder doppelklicken Sie es, oder wählen Sie es aus und drücken Sie
Enter), um seine Informationen in einem neuen Fenster zu öffnen, auf derselben Registerkarte,
etwas weiter unten und rechts. Mehrere Fenster können gleichzeitig offen sein, und das
Hauptfenster bleibt benutzbar; ein schon geöffnetes Paket wird stattdessen nach vorn
geholt. <b>Schließen</b> oder Escape schließt ein Fenster. Ein Fenster zeigt die Pakete so,
wie sie beim Öffnen waren. Klicken Sie auf eine Spaltenüberschrift, um danach zu sortieren;
ein erneuter Klick kehrt die Reihenfolge um.</p>
)"},
        {"Protokoll und Fortschritt", R"(
<h2>Das Protokoll unten</h2>
<ul>
<li>Zeigt jeden Befehl (in der Farbe des Werkzeugs) und seine Ausgabe, Silks Hinweise in
Grau, Warnungen in Orange und Fehler in Rot.</li>
<li>Der Text neben dem Fortschrittsbalken zeigt, was gerade läuft, einschließlich des
Fortschritts von Downloads und Builds.</li>
<li><b>Abbrechen</b> stoppt die laufende Paketverwaltung; <b>Protokoll leeren</b> leert den
Bereich (das Aktivitätsprotokoll behält alles).</li>
<li><b>Strg + Mausrad</b> über dem Protokoll ändert seine Schriftgröße (auch in den
Einstellungen).</li>
<li>Ziehen Sie die Leiste zwischen den Listen und dem Protokoll, um einem von beiden mehr
Platz zu geben.</li>
</ul>
)"},
        {"Datei > Einstellungen", R"(
<h2>Einstellungen (F2)</h2>
<ul>
<li><b>Paketverwaltungen</b>: haken Sie die zu verwendenden an; wählen Sie eine aus und
verwenden Sie die Schaltflächen <b>Hoch</b> und <b>Runter</b>, um die Reihenfolge
festzulegen, in der sie laufen. Nicht installierte Werkzeuge sind gekennzeichnet; die Statusleiste
kennzeichnet aktivierte Werkzeuge, die fehlen.</li>
<li><b>Farben</b>: die Farbe jedes Werkzeugs in den Listen und im Protokoll;
<b>Standardfarben</b> stellt sie wieder her.</li>
<li><b>Protokoll</b>: die Schriftgröße des Protokolls (6 bis 24 Punkt).</li>
<li><b>Dunkler Modus</b>: heller Text auf dunklem Hintergrund, mit der dunklen Variante des
GTK-Themas (wenn das Thema eine hat) und des Symbolthemas, damit die Symbole sichtbar
bleiben. Die Standardfarben der Werkzeuge ändern sich mit; selbst gewählte Farben
bleiben.</li>
<li><b>Sprache</b>: die Sprache des Fensters, seiner Meldungen und des Systembereichs:
<b>Systemvorgabe</b> folgt der Sprache der Arbeitsumgebung (Englisch, wenn Silk keine
Übersetzung dafür hat), oder wählen Sie Deutsch, English, Español, Français, Italiano oder
Português. Sie gilt, wenn Silk neu gestartet wird. Diese Hilfeseiten folgen ihr ebenfalls;
der Terminalmodus folgt
<tt>LANG</tt>.</li>
<li><b>Systembereich und Anmeldung</b>: das Symbol im Systembereich, automatische Suchen
nach Aktualisierungen und der Start von Silk bei der Anmeldung (siehe
<i>Systembereich</i>).</li>
<li><b>Bauen</b>: <b>Parallele Build-Jobs</b> setzt <tt>MAKEFLAGS=-jN</tt> für die
SlackBuilds, die sbopkg und slapt-src bauen (bis 256; der Dialog sagt, wie viele Prozessoren
der Rechner hat), hier und im Terminalmodus. Ohne Haken lässt Silk MAKEFLAGS unverändert.
Ein MAKEFLAGS in der eigenen Konfigurationsdatei eines Werkzeugs gewinnt immer: sbopkg liest
<tt>/etc/sbopkg/sbopkg.conf</tt> nach der Umgebung.</li>
</ul>
<p>Die aktivierten Werkzeuge werden in dieser Reihenfolge nummeriert; die Optionen
<tt>-1</tt> ... <tt>-4</tt> des Terminalmodus verwenden diese Nummern. Die Einstellungen
werden in <tt>~/.config/silk.conf</tt> gespeichert.</p>
)"},
        {"Datei > Werkzeugkonfiguration", R"(
<h2>Werkzeugkonfiguration (F3)</h2>
<p>Bearbeiten Sie die Konfigurationsdateien der Paketverwaltungen in /etc: slackpkg.conf,
mirrors und seine blacklist sowie, wenn slackpkg+ installiert ist, slackpkgplus.conf (seine
zusätzlichen Repositories und ihre Prioritäten); sbopkg.conf und seine blacklist;
slapt-getrc; slapt-srcrc. Nur die Dateien der in den Einstellungen aktivierten Werkzeuge
werden gelistet, in der dort festgelegten Reihenfolge der Werkzeuge.</p>
<ul>
<li>Wählen Sie links eine Datei (jede in der Farbe ihres Werkzeugs, wie in den Einstellungen festgelegt) und bearbeiten Sie sie
rechts.</li>
<li><b>Speichern...</b> zeigt Ihre Änderungen (entfernte Zeilen rot, hinzugefügte grün) und
jedes gefundene Problem: kein oder mehrere aktivierte slackpkg-Spiegel, eine fehlende
SOURCE-Zeile, ein Shell-Syntaxfehler. Nichts wird geschrieben, bevor Sie mit Ja
antworten.</li>
<li>Die vorige Version wird als <tt>&lt;file&gt;.silk.bak</tt> behalten; die Datei gehört
danach root und ist für andere Benutzer nicht beschreibbar.</li>
<li><b>Zurücksetzen</b> verwirft Ihre Änderungen. <b>Besitzer korrigieren</b> ist aktiv, wenn
eine Datei nicht root gehört oder von anderen beschrieben werden kann, und korrigiert das,
ohne den Inhalt zu ändern.</li>
</ul>
)"},
        {"Datei > Paketverwaltungen installieren", R"(
<h2>Paketverwaltungen installieren (F4)</h2>
<p>Installiert die Paketverwaltungen, mit denen Silk arbeitet, die noch nicht im System
sind.</p>
<ul>
<li><b>slackpkg</b>: das Paket von Slackware selbst, für Slackware 15.0 oder -current, wird
von mirrors.slackware.com heruntergeladen und nur installiert, wenn es zu der in Silk
eingebauten Prüfsumme passt. Aktivieren Sie danach einen Spiegel in /etc/slackpkg/mirrors
(Datei &gt; Werkzeugkonfiguration) und führen Sie einmal <tt>slackpkg update gpg</tt> als
root aus.</li>
<li><b>sbopkg</b>: sein Release-Paket wird von github.com/sbopkg heruntergeladen und nur
installiert, wenn es zu der in Silk eingebauten Prüfsumme passt.</li>
<li><b>slapt-get</b> und <b>slapt-src</b>: mit sbopkg aus ihren SlackBuilds von
SlackBuilds.org gebaut und installiert. slapt-src braucht slapt-get, und beide brauchen
sbopkg, daher hakt die Wahl eines davon an, was es braucht.</li>
<li>Silk listet die Schritte und fragt vor dem Start. Jeder Schritt muss gelingen, bevor der
nächste läuft. Eine installierte Paketverwaltung wird in den Einstellungen aktiviert.</li>
<li>Ein neues slapt-get braucht eine Paketquelle: prüfen Sie SOURCE= in slapt-getrc (Datei
&gt; Werkzeugkonfiguration).</li>
</ul>
<p>Beim ersten Start bietet Silk an, slackpkg und sbopkg zu installieren, wenn sie
fehlen.</p>
)"},
        {"Datei > Caches leeren", R"(
<h2>Caches leeren (F5)</h2>
<p>Heruntergeladene Pakete und Quellen sowie Build-Verzeichnisse werden nur zum
Neuinstallieren oder Neubauen wieder gebraucht. Die Liste zeigt jedes mit Ort und Größe; die
der aktivierten Werkzeuge, die etwas enthalten, sind angehakt.</p>
<ul>
<li><b>Ausgewählte leeren</b> fragt zuerst, leert und sagt, wie viel Platz frei wurde.</li>
<li><b>Größen aktualisieren</b> misst erneut.</li>
</ul>
<p>slapt-get und slapt-src verwenden ihren eigenen Befehl zum Leeren (ihre Paketlisten
bleiben). Bei den gebauten Paketen von sbopkg in /tmp werden nur <tt>*_SBo</tt>-Pakete
gelöscht, nie etwas anderes in /tmp.</p>
)"},
        {"Datei > Konfigurationsdateien (.new)", R"(
<h2>Konfigurationsdateien (.new) (F6)</h2>
<p>Bringt ein Paket eine neue Version einer Konfigurationsdatei, die Sie geändert haben,
wird Ihre Datei behalten und die neue daneben als <tt>&lt;file&gt;.new</tt> installiert.
Nach einer solchen Installation bietet Silk an, sie durchzusehen; dieses Fenster listet sie
jederzeit.</p>
<ul>
<li><b>Unterschiede zeigen</b> (oder Doppelklick): Ihre Zeilen in Rot, die neuen in
Grün.</li>
<li><b>Zusammenführen...</b>: wählen Sie für jede Änderung <i>Meine behalten</i>, <i>Neue
übernehmen</i> oder <i>Beide behalten</i>; die Registerkarte <b>Ergebnis</b> zeigt die
zusammengeführte Datei und kann noch bearbeitet werden. Beim Speichern wird Ihre Datei als
<tt>&lt;file&gt;.orig</tt> behalten und die .new-Datei entfernt. Dateien, die nur root lesen
kann, werden nach Rückfrage mit Administratorrechten gelesen.</li>
<li><b>Neue Datei verwenden</b>: die neue Version ersetzt Ihre (behalten als
<tt>&lt;file&gt;.orig</tt>).</li>
<li><b>Neue Datei löschen</b>: Ihre behalten und die neue verwerfen.</li>
</ul>
<p>Dateien, die Sie nicht anrühren, bleiben offen. Wie bei slackpkg werden die Kontodateien
(passwd, shadow, group, gshadow) und die Netzwerkkonfiguration nie angeboten.</p>
<p>Bevor die neue Version der Einstellungen einer Paketverwaltung (slackpkg.conf, mirrors,
slackpkgplus.conf, die Blacklists, sbopkg.conf, slapt-getrc, slapt-srcrc) verwendet oder
gelöscht wird, warnt Silk: eine neue mirrors-Datei hat meist keinen Spiegel aktiviert, und
slackpkg 16 läuft nicht mit einer veralteten slackpkg.conf. <b>Zusammenführen...</b>
behält Ihre Einstellungen.</p>
)"},
        {"Datei > Fehlende Bibliotheken", R"(
<h2>Fehlende Bibliotheken (F7)</h2>
<p>Listet die installierten Programme und Bibliotheken, die eine Bibliothek brauchen, die
nichts im System bereitstellt, sodass sie nicht starten oder nicht laden. Das passiert, wenn
eine Bibliothek auf eine neue Version aktualisiert wird (gegen die alte gebaute Programme
müssen neu gebaut werden) oder wenn ein Paket entfernt wird. Die Pakete von Slackware selbst
zeichnen ihre Abhängigkeiten nicht auf; diese Prüfung findet die fehlenden anhand der
Programme selbst.</p>
<p><b>Was tun</b> sagt, wie sich jede beheben lässt:</p>
<ul>
<li>ein Paket <b>installieren</b>: ein nicht installiertes Slackware-Paket hat die Bibliothek
(laut den Dateilisten von slackpkg, heruntergeladen von <tt>slackpkg update</tt>);</li>
<li>ein Paket <b>aktualisieren oder neu installieren</b>: es ist installiert, aber in einer
Version ohne die Bibliothek;</li>
<li>das Paket <b>neu bauen</b>: eine neuere Version der Bibliothek ist installiert; bauen Sie
es neu, z. B. aus der Registerkarte Suchen oder dem Abhängigkeitsbaum;</li>
<li><b>nicht in Slackware</b>: sie kommt vielleicht von einem SlackBuild.</li>
</ul>
<p>Plugins und Module (Dateien außerhalb der Programm- und Bibliotheksverzeichnisse)
scheitern erst, wenn sie verwendet werden, und gebündelte Programme in <tt>/opt</tt> haben
oft welche für optionale Funktionen; sie sind ausgeblendet, sofern <b>Plugins und Module
zeigen</b> nicht angehakt ist. Klicken Sie auf eine Spaltenüberschrift, um danach zu
sortieren; ein erneuter Klick kehrt die Reihenfolge um. Klicken Sie mit der rechten
Maustaste auf ein Paket (oder doppelklicken Sie es, oder wählen Sie es aus und drücken Sie
Enter), um seine Informationen zu öffnen. Das Fenster blockiert das Hauptfenster nicht.</p>
<p>Nach jeder Installation, Aktualisierung oder Entfernung führt Silk diese Prüfung selbst
aus und warnt im Protokoll vor Programmen und Bibliotheken, denen eine Bibliothek fehlt.
Dieselbe Analyse zeigt, welche installierten Pakete die Bibliotheken jedes Pakets verwenden
und aus welchen Paketen die Bibliotheken jedes Pakets kommen: die Registerkarten <b>Benötigt von</b> und <b>Braucht</b> der Paketinformationen und die Warnung vor einer Entfernung beruhen darauf. Im Terminal
führt <tt>silk libs</tt> diese Prüfung aus, und <tt>silk r</tt> warnt und fragt, bevor es
ein Paket entfernt, dessen Bibliotheken verwendet werden. Nur Bibliotheken
werden geprüft: Programme, die Skripte aufrufen, Perl- oder Python-Module und Datendateien
nicht.</p>
)"},
        {"Menü Hilfe", R"(
<h2>Hilfe</h2>
<ul>
<li><b>Silk benutzen</b> (F1): diese Hilfe.</li>
<li><b>Über Silk</b>: Version, die gefundenen Paketverwaltungen und die Versionen, mit denen
Silk getestet wurde, Danksagungen und Lizenz.</li>
</ul>
<p>Hat eine Paketverwaltung eine andere Version als die, mit der Silk getestet wurde, sagt
das Protokoll das beim Start von Silk: ihre Ausgabe könnte sich geändert haben.</p>
)"},
        {"Systembereich", R"(
<h2>Systembereich</h2>
<p>Mit <b>Ein Symbol im Systembereich zeigen</b> (Einstellungen) hält Silk ein Symbol im
Systembereich der Arbeitsumgebung (KDE Plasma, XFCE): das Logo, solange es keine
Aktualisierungen gibt, das Logo mit einem roten Smoking, wenn die Liste der
Aktualisierungen welche enthält.</p>
<ul>
<li>Sein Menü sagt, wie viele Aktualisierungen es gibt und wie viele davon
Sicherheitskorrekturen sind (oder dass eine Suche läuft oder fehlgeschlagen ist),
und hat <b>Silk öffnen</b>, <b>Nach Aktualisierungen suchen</b> (im Hintergrund: das Fenster
öffnet sich nicht) und <b>Beenden</b>.</li>
<li>Das Schließen des Hauptfensters blendet es nur aus; Silk läuft im Systembereich weiter.
<b>Beenden</b> im Menü des Systembereichs, oder Datei &gt; Beenden (Strg+Q), beendet es.</li>
<li><b>Automatisch nach Aktualisierungen suchen, alle N Stunden</b> (1 bis 40): Silk
aktualisiert die Repository-Daten und listet die Aktualisierungen jedes aktivierten
Werkzeugs, wie <b>Nach Aktualisierungen suchen</b>, ohne das Fenster zu öffnen. Es zählt ab
der letzten Suche, auch nach einem Neustart, und wartet nach dem Start von Silk zwei
Minuten. Es lässt eine Runde aus, solange Silk beschäftigt ist oder solange Sie Zeilen in
der Liste der Aktualisierungen angehakt haben.</li>
<li>Suchen im Hintergrund brauchen kein Passwort: polkit erlaubt dem Benutzer am Rechner,
einen eingeschränkten Helfer zu starten, der nur die Paketlisten aktualisieren und
Aktualisierungen listen kann, nie installieren, entfernen oder Dateien ändern. Dazu muss
Silk mit seiner polkit-Richtlinie in /usr installiert sein; sonst sagt das Protokoll, warum
die Suche nicht laufen kann. Installieren oder Aktualisieren fragt weiterhin nach dem
Passwort.</li>
<li><b>Silk bei der Anmeldung starten</b> fügt Silk dem Autostart der Arbeitsumgebung hinzu
(<tt>~/.config/autostart/silk.desktop</tt>). Mit dem Symbol im Systembereich startet Silk im
Systembereich; ohne es öffnet sich das Hauptfenster.</li>
<li>Hat die Arbeitsumgebung keinen Systembereich, ist die Option ausgegraut.</li>
<li>Es läuft immer nur ein Silk: Silk erneut zu starten (etwa aus dem Menü) holt das Fenster
des laufenden Silk hervor, ob es im Systembereich, minimiert oder hinter anderen Fenstern
ist, und das neue beendet sich. Bei der Anmeldung gestartet, während ein anderes Silk läuft,
beendet es sich ohne ein Wort.</li>
</ul>
)"},
        {"Terminalmodus", R"(
<h2>Terminalmodus</h2>
<p>Mit Argumenten arbeitet Silk nur im Terminal:
<tt>silk command [options] [programs]</tt>. Die Werkzeuge laufen im Terminal (über sudo,
wenn Sie nicht root sind), daher lassen sich ihre eigenen Fragen wie gewohnt
beantworten.</p>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><tt>u</tt>, <tt>update</tt></td><td>die Paketlisten aktualisieren und das System aktualisieren</td></tr>
<tr><td><tt>s</tt>, <tt>search</tt></td><td>Pakete und SlackBuilds suchen</td></tr>
<tr><td><tt>b</tt>, <tt>build</tt></td><td>Pakete herunterladen / SlackBuilds bauen</td></tr>
<tr><td><tt>i</tt>, <tt>install</tt></td><td>Pakete installieren / SlackBuilds bauen und installieren</td></tr>
<tr><td><tt>c</tt>, <tt>clean</tt></td><td>Caches leeren (zeigt ihre Größe und fragt)</td></tr>
<tr><td><tt>r</tt>, <tt>remove</tt></td><td>Pakete mit removepkg entfernen, einmal; mit
<tt>-[1-4]</tt> über diese Werkzeuge</td></tr>
<tr><td><tt>l</tt>, <tt>list</tt></td><td>Pakete auflisten</td></tr>
<tr><td><tt>info</tt></td><td>Details installierter Pakete (ohne root)</td></tr>
<tr><td><tt>libs</tt></td><td>Programme und Bibliotheken, denen eine Bibliothek fehlt, und
was das beheben würde (ohne root; <tt>-p</tt> auch Plugins)</td></tr>
<tr><td><tt>changelog</tt></td><td>die ChangeLog-Einträge, die neuer sind als die installierte Version,
mit gekennzeichneten Sicherheitskorrekturen (ohne root; aus der letzten Aktualisierung der Werkzeuge)</td></tr>
</table>
<p>Optionen: <tt>-y</tt> nicht fragen; <tt>--force</tt> auch laufen, während ein anderes
Paketwerkzeug am Werk ist (sonst listet Silk es auf und hört auf); <tt>-1</tt> ... <tt>-4</tt> welche Werkzeuge in
welcher Reihenfolge laufen (z. B. <tt>silk u -31</tt>); <tt>-f</tt> oder <tt>--files</tt> mit info,
auch die Dateien auflisten; <tt>-p</tt> oder <tt>--plugins</tt> mit libs, auch Plugins und
Module; <tt>-h</tt> oder <tt>--help</tt> zeigt all das und die aktuelle Nummerierung der
Werkzeuge; <tt>--version</tt> zeigt die Version.</p>
<p><tt>remove</tt> listet auch die SlackBuild-Pakete, die nur die entfernten brauchten (wie
das Fenster), und den Befehl, sie zu entfernen; sie bleiben installiert.</p>
<p>Vor <tt>update</tt>, <tt>install</tt> und <tt>build</tt> prüft Silk den freien
Speicherplatz wie das Fenster und fragt, ob es starten soll, wenn er knapp ist; <tt>-y</tt>
oder <tt>--force</tt> starten nach der Warnung, und ohne Terminal zum Fragen hört es
auf.</p>
<p>Zurückgehaltene Pakete: <tt>update</tt> lässt die in Silks eigener Liste
zurückgehaltenen Pakete aus der Aktualisierung von sbopkg heraus. slackpkg, slapt-get und
slapt-src aktualisieren dort alles, was sie anbieten (Silk sagt das, wenn Pakete
zurückgehalten werden); slackpkg, slapt-get und sbopkg folgen ihren eigenen Listen, die
<b>Ausgewählte zurückhalten</b> ebenfalls füllt.</p>
)"},
        {"Aktivitätsprotokoll und Probleme", R"(
<h2>Aktivitätsprotokoll</h2>
<p>Silk hält fest, was es tut, in <tt>~/.local/state/silk/silk.log</tt>: die Versionen des
Systems und der Werkzeuge beim Start, Ihre Aktionen und Antworten, jeden Befehl, seine
Ausgabe und seinen Rückgabewert sowie die Prüfungen danach. Nur Sie können es lesen. Wird es
größer als 4 MB, wird es in <tt>silk.log.1</tt> umbenannt (bis <tt>.5</tt>; das älteste
entfällt).</p>
<p><b>Wenn etwas schiefgeht</b>, notieren Sie ungefähr, wann es passiert ist: das Protokoll
zeigt genau, was getan wurde und was die Werkzeuge geantwortet haben. Starten Sie Silk als
Ihr normaler Benutzer (nicht als root), damit das Protokoll das in Ihrem Home-Verzeichnis
ist.</p>
)"},
    };
    return topics;
}

} // namespace silk
