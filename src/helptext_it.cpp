// The help text in Italian: a translation of helptext.cpp, topic by topic.
// Keep it in step with the English text.
#include "helptext.h"

namespace silk {

const std::vector<HelpTopic>& helpTopicsIt() {
    static const std::vector<HelpTopic> topics = {
        {"Panoramica", R"(
<h2>Usare Silk</h2>
<p>Silk è un'interfaccia per i gestori di pacchetti di Slackware <b>slapt-get</b>,
<b>slapt-src</b>, <b>sbopkg</b> e <b>slackpkg</b>. Esegue quelli abilitati, ne
mostra i risultati in elenchi e permette di spuntare cosa aggiornare, installare o
rimuovere.</p>
<ul>
<li>Avviato senza argomenti, Silk apre questa finestra. Con argomenti
(<tt>silk u</tt>, <tt>silk s name</tt> ...) funziona solo nel terminale; vedere
<i>Modalità terminale</i>.</li>
<li>La finestra gira con l'utente normale. La prima volta che un gestore di pacchetti deve
essere eseguito, Silk chiede una volta la password di amministratore e avvia un piccolo
programma di supporto che gira come root e accetta solo un insieme fisso di azioni.</li>
<li>Dopo ogni installazione, aggiornamento o rimozione, Silk controlla da sé i pacchetti
installati e avvisa se qualcosa non è stato completato.</li>
<li>Tutto ciò che Silk fa viene registrato nel registro attività; vedere
<i>Registro attività e problemi</i>.</li>
</ul>
<p>Scegliere un argomento a sinistra.</p>
)"},
        {"Scheda Slackware", R"(
<h2>Slackware</h2>
<p>Tutti i pacchetti della versione di Slackware: le serie principali, <i>extra</i>,
<i>pasture</i> e <i>testing</i>, con la versione più recente da <i>patches</i>.</p>
<ul>
<li><b>Serie</b>: mostrare una sola serie.</li>
<li><b>Solo pacchetti non installati</b> (spuntato in modo predefinito): nascondere ciò che è
installato e aggiornato. Togliere la spunta per vedere l'intera versione.</li>
<li><b>Filtro</b>: mostrare solo i nomi o le descrizioni che contengono il testo.</li>
<li>La colonna Stato dice <i>non installato</i>, <i>installato</i> o <i>versione precedente
installata</i>.</li>
<li><b>Installa selezionati</b> usa slackpkg o slapt-get, quello che viene prima tra gli
strumenti abilitati; la nota sopra l'elenco dice quale. Un pacchetto installato nella
versione elencata viene reinstallato (togliere la spunta a <b>Solo pacchetti non
installati</b> per vederlo).</li>
<li><b>Trattieni selezionati</b> e <b>Trattenuti...</b>: impedire che i pacchetti vengano
aggiornati, come nella <i>Scheda Aggiornamenti</i>. Un pacchetto viene trattenuto
nell'elenco di Silk e sia nella <tt>blacklist</tt> di slackpkg sia nell'<tt>EXCLUDE=</tt> di
slapt-get (quelli abilitati), qualunque dei due lo installi.</li>
</ul>
<p>L'elenco viene dagli elenchi di pacchetti che slackpkg (o slapt-get) scarica. Se la
scheda dice che non è stato trovato, controllare gli aggiornamenti una volta con uno dei
due abilitato.</p>
)"},
        {"Scheda Aggiornamenti", R"(
<h2>Aggiornamenti</h2>
<p>Silk si apre su questa scheda.</p>
<ul>
<li><b>Controlla aggiornamenti</b> chiede a ogni gestore di pacchetti abilitato, nell'ordine
impostato nelle Preferenze, quali pacchetti installati hanno versioni più recenti.</li>
<li><b>Aggiorna prima i dati dei repository</b>: scaricare gli elenchi di pacchetti degli
strumenti prima di controllare (consigliato; togliere la spunta per controllare velocemente
con gli elenchi che si hanno).</li>
<li>A destra della barra di stato: <b>Dati aggiornati 2 ore fa</b> (l'aggiornamento più vecchio degli strumenti abilitati),
oppure <b>Stato dei mirror: 1 avviso</b> in ambra. Tenere il mouse sopra per vedere il
mirror di ogni strumento, quando i suoi dati sono stati aggiornati e la data della voce più
recente del suo ChangeLog, e gli avvisi: un mirror che un aggiornamento non è riuscito a
raggiungere, dati non aggiornati da 7 giorni o più, o un mirror di Slackware rimasto
indietro (la voce più recente del suo ChangeLog è più vecchia di quella di un'altra fonte
della stessa versione, p. es. la fonte OFFICIAL di slapt-get, sebbene sia stato aggiornato
più di un giorno dopo). Fare clic per scrivere le stesse informazioni nel registro. Gli avvisi vanno nel registro anche dopo ogni controllo.
Silk non contatta nessun server per questo: legge ciò che gli strumenti hanno scaricato.
sbopkg conserva le date dei file del server, quindi l'ora del suo aggiornamento si conosce
solo dopo che Silk l'ha aggiornato.</li>
<li>Ogni riga è un aggiornamento offerto da uno strumento, nel colore dello strumento. Lo
stesso pacchetto può comparire due volte quando due strumenti lo offrono; aggiornandolo con
uno dei due, l'altra riga scompare.</li>
<li>Spuntare quelli voluti e premere <b>Aggiorna selezionati</b>. Silk chiede prima; vedere
<i>Installare, aggiornare, rimuovere</i>.</li>
<li>Un piccolo triangolo giallo con un punto esclamativo tra la casella e il nome:
il ChangeLog del pacchetto segna una modifica
successiva alla versione installata come correzione di sicurezza (<tt>(* Security fix *)</tt>).
Il conteggio sopra l'elenco dice quante ce ne sono. Fare clic destro sulla riga per leggere
le modifiche nella scheda <b>Changelog</b> (vedere <i>Informazioni sul pacchetto</i>).</li>
<li><b>Trattieni selezionati</b> trattiene i pacchetti spuntati: Silk li aggiunge al proprio
elenco (<tt>~/.config/silk-held</tt>) e non li offre né li aggiorna più, qualunque sia lo
strumento, slapt-src compreso. Una riga di slackpkg, slapt-get o sbopkg viene aggiunta anche
all'elenco proprio di quello strumento (la <tt>/etc/slackpkg/blacklist</tt> di slackpkg,
l'<tt>EXCLUDE=</tt> di slapt-get in <tt>slapt-getrc</tt>, la <tt>/etc/sbopkg/blacklist</tt>
di sbopkg), così che lo strumento lo escluda anche nel terminale. <b>Trattenuti...</b>
elenca i pacchetti trattenuti e dove è trattenuto ciascuno; spuntare quelli da rilasciare
(da tutti gli elenchi) e controllare di nuovo gli aggiornamenti per vederli. I modelli negli
elenchi degli strumenti (p. es. <tt>kernel-.*</tt>) si modificano in <i>File &gt;
Configurazione degli strumenti</i>. Entrambi i pulsanti sono anche nelle schede
<i>Slackware</i>, <i>Cerca &amp; installa</i> e <i>Installati</i>.</li>
</ul>
<p>I ChangeLog sono quelli che gli strumenti scaricano quando si aggiornano: quello di
slackpkg (e dei repository di slackpkg+), quello di slapt-get e quello di sbopkg. slapt-src
non ne conserva nessuno, quindi i suoi aggiornamenti non hanno changelog. Il ChangeLog di
SlackBuilds.org non segna correzioni di sicurezza, quindi gli aggiornamenti di sbopkg non
sono mai segnati.</p>
<p>La colonna <b>Serie / Categoria</b> mostra la serie di Slackware (a, ap, kde, ...) dei
pacchetti di Slackware stesso e la categoria di SlackBuilds.org (audio, games, system, ...)
degli SlackBuild: le righe di sbopkg e slapt-src, e i pacchetti installati compilati da uno
script SBo (etichetta di compilazione <tt>_SBo</tt>). Le categorie vengono dalle copie del
repository di sbopkg e slapt-src. Gli altri pacchetti non hanno né l'una né l'altra. Le
schede Cerca &amp; installa e Installati hanno la stessa colonna.</p>
<p>La colonna <b>Descrizione</b> mostra la descrizione breve del pacchetto, come nelle schede
Slackware e Cerca &amp; installa. Un pacchetto nuovo invece che un aggiornamento (i
pacchetti nuovi di slackpkg) ha la colonna <b>Installato</b> vuota.</p>
)"},
        {"Scheda Cerca & installa", R"(
<h2>Cerca &amp; installa</h2>
<ul>
<li>Digitare un nome (lettere, cifre e <tt>. _ + -</tt>) e premere <b>Invio</b> o
<b>Cerca</b>. Vengono interrogati tutti i gestori di pacchetti abilitati.</li>
<li>Le righe mostrano lo strumento, la versione offerta, la versione installata (se c'è) e
una descrizione. Per gli SlackBuild la versione offerta è data per intero, con architettura,
compilazione ed etichetta (p. es. <tt>1.5.5-x86_64-1_SBo</tt>), come quella installata, così
che le due si possano confrontare.</li>
<li>Spuntare i pacchetti e premere <b>Installa selezionati</b>. I pacchetti spuntati in
ricerche precedenti restano spuntati nell'elenco, così che una sola installazione riunisca
più ricerche. Un pacchetto già installato
viene aggiornato quando è offerta una versione più recente; uno di slackpkg o slapt-get
installato nella stessa versione viene reinstallato (<tt>slackpkg reinstall</tt>,
<tt>slapt-get --install --reinstall</tt>).</li>
<li><b>Trattieni selezionati</b> e <b>Trattenuti...</b>: impedire che i pacchetti vengano
aggiornati, come nella <i>Scheda Aggiornamenti</i>.</li>
</ul>
<p>Un pacchetto di SlackBuilds.org si può di solito compilare con slapt-src o con sbopkg: la
colonna Strumento dice quale riga è quale.</p>
)"},
        {"Scheda Installati", R"(
<h2>Installati</h2>
<ul>
<li>Tutti i pacchetti installati, con versione, origine (Slackware, SlackBuilds.org, ...),
serie o categoria (vedere <i>Scheda Aggiornamenti</i>) e descrizione. La descrizione è
quella che il pacchetto porta con sé, quindi anche i pacchetti compilati in proprio
hanno la loro.</li>
<li><b>Serie</b>: mostrare una sola serie di Slackware. <b>Categoria</b>: mostrare una sola
categoria di SlackBuilds.org, oppure <i>(altri)</i>: i pacchetti che non hanno né serie né
categoria, come i pacchetti di terze parti e quelli compilati in proprio. Scegliendo un valore
in uno dei due, l'altro torna su <i>Tutte</i>.</li>
<li><b>Filtro</b>: digitare parte di un nome, di una descrizione, di un'origine, di una serie
o di una categoria (p. es. <tt>kde</tt>, <tt>games</tt>, <tt>editor</tt>).</li>
<li><b>Ricarica</b>: rileggere l'elenco (Silk lo fa anche dopo ogni modifica).</li>
<li>Spuntare i pacchetti e premere <b>Rimuovi selezionati</b>. Silk avvisa quando altri
pacchetti installati hanno bisogno di ciò che si sta rimuovendo.</li>
<li><b>Trattieni selezionati</b> e <b>Trattenuti...</b>: impedire che i pacchetti vengano
aggiornati, come nella <i>Scheda Aggiornamenti</i>. I pacchetti installati vengono
trattenuti nell'elenco proprio di Silk, qualunque strumento li abbia installati.</li>
</ul>
)"},
        {"Elenchi: mouse e tasti", R"(
<h2>Lavorare con gli elenchi</h2>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><b>Clic su una casella</b></td><td>spuntare il pacchetto o togliergli la spunta</td></tr>
<tr><td><b>Doppio clic su una riga</b></td><td>spuntarla o toglierle la spunta (negli elenchi
della finestra principale; negli elenchi delle finestre di informazioni sul pacchetto e di
Librerie mancanti apre le informazioni del pacchetto)</td></tr>
<tr><td><b>Spazio</b> o <b>Invio</b></td><td>spuntare le righe selezionate (selezionarne
diverse con Maiusc + frecce o Maiusc + clic); se sono già tutte spuntate, togliere loro la
spunta</td></tr>
<tr><td><b>Maiusc + clic</b></td><td>spuntare (o togliere la spunta a) tutte le righe
dall'ultima cliccata fino a questa</td></tr>
<tr><td><b>Clic destro su un pacchetto</b>, o il tasto <b>Menu</b> (Maiusc + F10)</td><td>aprire
le sue informazioni (vedere <i>Informazioni sul pacchetto</i>); funziona in ogni elenco di
pacchetti</td></tr>
<tr><td><b>Clic sul titolo di una colonna</b></td><td>ordinare per quella colonna; un altro
clic inverte l'ordine</td></tr>
<tr><td><b>Seleziona tutti / Seleziona nessuno</b></td><td>spuntare tutte le righe che i filtri
mostrano, o togliere la spunta a tutte le righe spuntate</td></tr>
<tr><td><b>Ctrl + A</b></td><td>spuntare tutte le righe che i filtri mostrano, come fa <b>Seleziona
tutti</b>, ed evidenziarle (Spazio poi toglie la spunta a tutte)</td></tr>
<tr><td><b>Ctrl + Maiusc + A</b></td><td>togliere la spunta a tutte le righe spuntate, come fa
<b>Seleziona nessuno</b></td></tr>
<tr><td><b>Alt + 1</b> ... <b>Alt + 4</b></td><td>mostrare la scheda Slackware, Aggiornamenti,
Cerca &amp; installa o Installati</td></tr>
</table>
<p>Un pacchetto spuntato resta sempre nell'elenco, qualunque siano il filtro, la scelta di
Serie o Categoria o la ricerca: spuntare dei pacchetti, cambiare il filtro (o cercare di
nuovo), spuntarne altri e agire su tutti in una volta. Un pacchetto a cui si toglie la
spunta e che i filtri nasconderebbero resta visibile finché non cambiano.</p>
<p>I colori delle righe indicano quale gestore di pacchetti le ha offerte; si impostano nelle
Preferenze.</p>
)"},
        {"Installare, aggiornare, rimuovere", R"(
<h2>Prima e dopo una modifica</h2>
<p>Premere <b>Installa</b>, <b>Aggiorna</b> o <b>Rimuovi selezionati</b> apre una conferma con
l'elenco dei pacchetti. Non succede nulla finché non si risponde <b>Sì</b>. Fare clic
destro su un pacchetto dell'elenco (o premere il tasto Menu) per vederne le informazioni;
quella finestra resta in primo piano finché non la si chiude.</p>
<p>Prima di ciò, Silk controlla lo spazio libero su disco dove gli strumenti scriveranno: le
loro cartelle di download, le cartelle di compilazione degli SlackBuild (il <tt>TMP</tt> di
sbopkg, p. es. <tt>/tmp/SBo</tt>, e il <tt>BUILDDIR</tt> di slapt-src), i sorgenti e i
pacchetti compilati di sbopkg, e <tt>/</tt>, dove vengono installati i pacchetti. Quando un
file system ha meno di 5 GB liberi e vi si compilano SlackBuild, o meno di 1 GB negli altri
casi, Silk dice quale e chiede: <b>Annulla</b> (liberare un po' di spazio, p. es. con
<i>File &gt; Pulisci cache</i>) o <b>Avvia comunque</b> (va bene quando i pacchetti sono
piccoli).</p>
<ul>
<li><i>I pacchetti in corsivo</i> sono aggiunti dagli strumenti: dipendenze che verranno
anch'esse installate o compilate, o altri pacchetti che slapt-get aggiorna strada facendo.
Silk li trova chiedendo prima agli strumenti (slapt-get e slapt-src) o leggendo da sé i
requisiti degli SlackBuild (sbopkg, che non gestisce le dipendenze).</li>
<li>Avvisi in arancione: pacchetti che slapt-get <b>rimuoverebbe</b> a causa di conflitti,
problemi segnalati dagli strumenti e, in una rimozione, pacchetti installati che hanno
bisogno di ciò che si rimuove: quelli che lo dichiarano (SlackBuild, pacchetti di slapt-get)
e quelli i cui programmi o librerie usano le sue librerie condivise, il che copre anche i
pacchetti di Slackware stesso. Una libreria fornita anche da un altro pacchetto installato
non conta.</li>
<li>Le dipendenze SlackBuild mancanti (sbopkg, slapt-src) hanno una casella e sono spuntate:
togliere la spunta a una per <b>saltarla</b>, p. es. quando un altro pacchetto fornisce già
ciò che essa dà (<tt>nodejs24-bin</tt> invece di <tt>nodejs22</tt>). Silk mostra in arancione
ciò che non verrà compilato; la compilazione può fallire senza di esso. A slapt-src viene
allora detto di non cercare dipendenze (<tt>-n</tt>), e Silk gli passa quelle ancora
spuntate.</li>
<li>Gli SlackBuild (sbopkg, slapt-src) vengono elencati e compilati in <b>ordine di
dipendenza</b>: ciascuno dopo i pacchetti di cui ha bisogno tra quelli da compilare, anche
attraverso altri (se A richiede B e B richiede C e D, selezionare A, B, C e D compila C, D,
B, A). I pacchetti che non dipendono l'uno dall'altro mantengono l'ordine dell'elenco.</li>
<li>In una rimozione, i pacchetti SlackBuild di cui <b>ha bisogno solo ciò che si rimuove</b>
sono elencati in corsivo, <b>senza spunta</b>, p. es. <i>gtest (non più richiesto, richiesto
da: 2geom)</i>: spuntarne uno per rimuoverlo anch'esso. Silk segue i requisiti degli
SlackBuild (<tt>REQUIRES</tt>) di ciò che si rimuove, direttamente e attraverso altri, e
offre i pacchetti <tt>_SBo</tt> installati di cui nient'altro di installato ha bisogno e le
cui librerie condivise nessun altro programma installato usa. I pacchetti di Slackware
stesso non vengono mai offerti. Se se ne spunta uno di cui ha bisogno un altro pacchetto
elencato che resta, Silk lo mantiene e lo dice in arancione. Limiti: Slackware non registra
perché un pacchetto è stato installato, quindi può essere offerta una dipendenza che si usa
anche direttamente, o che serve solo per compilare (di nuovo necessaria al prossimo
aggiornamento); i moduli Python o Perl che uno script importa non si vedono; le dipendenze
opzionali (<tt>%README%</tt>) non vengono mai seguite. Per questo partono senza spunta.</li>
<li><b>Albero delle dipendenze...</b> (per gli SlackBuild) mostra tutte le dipendenze dal basso
verso l'alto: ogni pacchetto dopo quelli di cui ha bisogno, che è l'ordine di compilazione.
Quelle mancanti sono spuntate: togliere la spunta a una per saltarla. Spuntare quelle
installate per <b>ricompilarle</b> anch'esse. Fare clic destro su un pacchetto (o premere il
tasto Menu) per vederne le informazioni, come nella conferma.</li>
</ul>
<h2>Un altro strumento di pacchetti al lavoro</h2>
<p>Prima di un controllo degli aggiornamenti, un'installazione, un aggiornamento o una
rimozione, Silk cerca uno strumento di pacchetti già in esecuzione fuori da Silk (slackpkg,
sbopkg, slapt-get, slapt-src, installpkg, upgradepkg, removepkg, pkgtool) e un file di blocco
lasciato da slackpkg in <tt>/var/lock</tt>. Due strumenti che modificano pacchetti nello
stesso momento possono rendere incoerente il database dei pacchetti, quindi Silk li elenca e
chiede: <b>Annulla</b> (la scelta predefinita) o <b>Esegui comunque</b>. Le ricerche e i
comandi in sola lettura degli strumenti non contano. Un controllo in background aspetta e
riprova un'ora dopo. slackpkg non viene eseguito finché esiste il suo file di blocco; se
nessuno slackpkg è in esecuzione, eliminare il file come root.</p>
<p>Mentre un gestore di pacchetti è in esecuzione, il registro in basso mostra il suo output
e <b>Annulla</b> lo ferma (Silk avvisa che interrompere un'installazione può lasciare un
pacchetto installato a metà).</p>
<p>Quando slackpkg stesso è tra gli aggiornamenti, Silk lo aggiorna per primo, da solo,
e aggiorna i suoi dati dei pacchetti prima degli altri: un nuovo slackpkg può conservare i
dati in modo diverso. Se porta un nuovo slackpkg.conf (o slackpkgplus.conf), gli altri suoi
pacchetti attendono: unire il file .new, poi cercare di nuovo gli aggiornamenti.</p>
<p>Alla fine Silk controlla i pacchetti installati: il registro dice <i>Verificato: tutte le
... operazioni sono state completate</i>, oppure un messaggio elenca ciò che non è stato
completato. Se è stato aggiornato un kernel o sono stati installati nuovi file di
configurazione (.new), Silk lo dice.</p>
)"},
        {"Informazioni sul pacchetto", R"(
<h2>Informazioni sul pacchetto</h2>
<p>Fare <b>clic destro</b> su un pacchetto installato in qualsiasi elenco, oppure selezionarlo
e premere il tasto <b>Menu</b> (Maiusc + F10). Ogni pacchetto si apre in una finestra propria,
che non blocca la finestra principale. Mostra versione, architettura, compilazione e origine
del pacchetto, data di installazione, dimensione, serie o categoria e da dove è stato
installato, e queste schede:</p>
<ul>
<li><b>Descrizione</b>: i collegamenti si possono cliccare.</li>
<li><b>File</b>: tutti i file del pacchetto; digitare nel filtro per trovarne uno.</li>
<li><b>Script di installazione</b>: il doinst.sh del pacchetto, quando ne ha uno.</li>
<li><b>Cronologia</b>: le versioni precedenti, quando ciascuna è stata installata e quando è
stata aggiornata o rimossa.</li>
<li><b>Changelog</b>: le voci del ChangeLog più recenti della versione installata, dalla più
recente, con le correzioni di sicurezza segnate; i collegamenti si possono cliccare. Compare
per un aggiornamento e per qualsiasi pacchetto con voci più recenti nel suo ChangeLog (quello
di Slackware, di slackpkg+ o di SlackBuilds.org, in base all'etichetta di compilazione).</li>
<li><b>Richiesto da</b>: i pacchetti che dipendono da questo. Due fonti: ciò che gli
SlackBuild e i pacchetti di terze parti dichiarano (direttamente o attraverso altri) e,
segnati come <i>libreria condivisa</i>, i pacchetti installati i cui programmi o librerie
usano le librerie condivise di questo pacchetto. I pacchetti di Slackware stesso non
dichiarano dipendenze, quindi per loro conta il secondo tipo. In modo predefinito solo i
pacchetti installati (sono quelli coinvolti se lo si rimuove); togliere la spunta a <i>Solo
pacchetti installati</i> per vedere tutti quelli dichiarati nei repository.</li>
<li><b>Richiede</b>: al contrario, ciò di cui questo pacchetto ha bisogno, in due parti.
<i>Dipendenze dichiarate</i>: ciò che il suo SlackBuild (REQUIRES) o pacchetto slapt-get
dichiara, direttamente o attraverso altri; quelle non installate sono in grigio (le
alternative di slapt-get, <i>a | b</i>, sono tutte elencate, quindi una di esse può
esserlo). <i>Librerie condivise</i>: i pacchetti installati che forniscono le librerie che
i suoi programmi e librerie usano e, per prima e in arancione, qualsiasi libreria che nulla
fornisce, con ciò che risolverebbe il problema.</li>
</ul>
<p>In <b>Richiesto da</b> e <b>Richiede</b>, fare clic destro su un pacchetto installato (o
doppio clic, oppure selezionarlo e premere Invio) per aprirne le informazioni in una nuova
finestra, sulla stessa scheda, un po' più in basso e a destra. Possono essere aperte più
finestre insieme e la finestra principale resta utilizzabile; un pacchetto già aperto viene
invece portato in primo piano. <b>Chiudi</b> o Esc chiude una finestra. Una finestra mostra i
pacchetti come erano quando è stata aperta. Fare clic sul titolo di una colonna per ordinare
in base a essa; un altro clic inverte l'ordine.</p>
)"},
        {"Registro e avanzamento", R"(
<h2>Il registro in basso</h2>
<ul>
<li>Mostra ogni comando (nel colore dello strumento) e il suo output, le note di Silk in
grigio, gli avvisi in arancione e gli errori in rosso.</li>
<li>Il testo accanto alla barra di avanzamento mostra ciò che è in esecuzione, compreso
l'avanzamento di download e compilazioni.</li>
<li><b>Annulla</b> ferma il gestore di pacchetti in esecuzione; <b>Pulisci registro</b> svuota
il pannello (il registro attività conserva tutto).</li>
<li><b>Ctrl + rotellina del mouse</b> sul registro cambia la dimensione del carattere (anche
nelle Preferenze).</li>
<li>Trascinare la barra tra gli elenchi e il registro per dare più spazio all'uno o
all'altro.</li>
</ul>
)"},
        {"File > Preferenze", R"(
<h2>Preferenze (F2)</h2>
<ul>
<li><b>Gestori di pacchetti</b>: spuntare quelli da usare; selezionarne uno e usare i pulsanti
<b>Su</b> e <b>Giù</b> per impostare l'ordine in cui vengono eseguiti. Gli strumenti non installati sono segnati; la barra di
stato segna gli strumenti abilitati che mancano.</li>
<li><b>Colori</b>: il colore di ogni strumento negli elenchi e nel registro;
<b>Colori predefiniti</b> li ripristina.</li>
<li><b>Registro</b>: la dimensione del carattere del registro (da 6 a 24 punti).</li>
<li><b>Modalità scura</b>: testo chiaro su sfondo scuro, con la variante scura del tema GTK
(quando il tema ne ha una) e del tema di icone, così che le icone restino visibili. I colori
predefiniti degli strumenti cambiano con essa; i colori scelti restano.</li>
<li><b>Lingua</b>: la lingua della finestra, dei suoi messaggi e dell'area di notifica:
<b>Predefinita di sistema</b> segue la lingua del desktop (inglese quando Silk non ha una
traduzione per essa), oppure scegliere Deutsch, English, Español, Français, Italiano o
Português. Si applica quando Silk viene riavviato. Anche queste pagine di aiuto la seguono;
la modalità terminale segue
<tt>LANG</tt>.</li>
<li><b>Area di notifica e accesso</b>: l'icona nell'area di notifica, i controlli automatici
degli aggiornamenti e l'avvio di Silk all'accesso (vedere <i>Area di notifica</i>).</li>
<li><b>Compilazione</b>: <b>Processi di compilazione paralleli</b> imposta
<tt>MAKEFLAGS=-jN</tt> per gli SlackBuild che sbopkg e slapt-src compilano (fino a 256; la
finestra di dialogo dice quanti processori ha il computer), qui e nella modalità terminale.
Senza spunta, Silk non tocca MAKEFLAGS. Un MAKEFLAGS impostato nel file di configurazione
proprio di uno strumento vince sempre: sbopkg legge <tt>/etc/sbopkg/sbopkg.conf</tt> dopo
l'ambiente.</li>
</ul>
<p>Gli strumenti abilitati sono numerati in quest'ordine; le opzioni <tt>-1</tt> ...
<tt>-4</tt> della modalità terminale usano questi numeri. Le impostazioni sono salvate in
<tt>~/.config/silk.conf</tt>.</p>
)"},
        {"File > Configurazione degli strumenti", R"(
<h2>Configurazione degli strumenti (F3)</h2>
<p>Modificare i file di configurazione dei gestori di pacchetti in /etc: slackpkg.conf,
mirrors e la sua blacklist e, quando slackpkg+ è installato, slackpkgplus.conf (i suoi
repository aggiuntivi e le loro priorità); sbopkg.conf e la sua blacklist; slapt-getrc;
slapt-srcrc. Sono elencati solo i file degli strumenti abilitati nelle Preferenze,
nell'ordine degli strumenti lì impostato.</p>
<ul>
<li>Scegliere un file a sinistra (ciascuno nel colore del suo strumento, come impostato nelle Preferenze) e modificarlo
a destra.</li>
<li><b>Salva...</b> mostra le modifiche (righe rimosse in rosso, aggiunte in verde) e ogni
problema trovato: nessun mirror di slackpkg abilitato o più di uno, una riga SOURCE mancante,
un errore di sintassi della shell. Non viene scritto nulla finché non si risponde Sì.</li>
<li>La versione precedente viene conservata come <tt>&lt;file&gt;.silk.bak</tt>; il file
risulta di proprietà di root e non scrivibile dagli altri utenti.</li>
<li><b>Ripristina</b> scarta le modifiche. <b>Correggi proprietario</b> è attivo quando un file
non è di proprietà di root o può essere scritto da altri, e lo corregge senza cambiarne il
contenuto.</li>
</ul>
)"},
        {"File > Installa gestori di pacchetti", R"(
<h2>Installa gestori di pacchetti (F4)</h2>
<p>Installa i gestori di pacchetti con cui Silk lavora che non sono ancora nel sistema.</p>
<ul>
<li><b>slackpkg</b>: il pacchetto di Slackware stesso, per Slackware 15.0 o -current, viene
scaricato da mirrors.slackware.com e installato solo se corrisponde al checksum incluso in
Silk. Poi abilitare un mirror in /etc/slackpkg/mirrors (File &gt; Configurazione degli
strumenti) ed eseguire una volta <tt>slackpkg update gpg</tt> come root.</li>
<li><b>sbopkg</b>: il suo pacchetto di rilascio viene scaricato da github.com/sbopkg e
installato solo se corrisponde al checksum incluso in Silk.</li>
<li><b>slapt-get</b> e <b>slapt-src</b>: compilati e installati con sbopkg dai loro SlackBuild
di SlackBuilds.org. slapt-src richiede slapt-get, ed entrambi richiedono sbopkg, quindi
sceglierne uno spunta ciò di cui ha bisogno.</li>
<li>Silk elenca i passi e chiede prima di iniziare. Ogni passo deve riuscire prima che venga
eseguito il successivo. Un gestore installato viene abilitato nelle Preferenze.</li>
<li>Un nuovo slapt-get ha bisogno di una fonte di pacchetti: controllare SOURCE= in
slapt-getrc (File &gt; Configurazione degli strumenti).</li>
</ul>
<p>Al primo avvio, Silk propone di installare slackpkg e sbopkg quando mancano.</p>
)"},
        {"File > Pulisci cache", R"(
<h2>Pulisci cache (F5)</h2>
<p>I pacchetti e i sorgenti scaricati, e le cartelle di compilazione, servono di nuovo solo
per reinstallare o ricompilare. L'elenco mostra ciascuno con la sua posizione e dimensione;
quelli degli strumenti abilitati che contengono qualcosa sono spuntati.</p>
<ul>
<li><b>Pulisci selezionati</b> chiede prima, pulisce e dice quanto spazio è stato
liberato.</li>
<li><b>Aggiorna dimensioni</b> misura di nuovo.</li>
</ul>
<p>slapt-get e slapt-src usano il proprio comando di pulizia (mantenendo i loro elenchi di
pacchetti). Per i pacchetti compilati di sbopkg in /tmp, vengono eliminati solo i pacchetti
<tt>*_SBo</tt>, mai nient'altro in /tmp.</p>
)"},
        {"File > File di configurazione (.new)", R"(
<h2>File di configurazione (.new) (F6)</h2>
<p>Quando un pacchetto porta una nuova versione di un file di configurazione che è stato
modificato, il file attuale viene mantenuto e quello nuovo viene installato accanto come
<tt>&lt;file&gt;.new</tt>. Dopo un'installazione del genere Silk propone di esaminarli;
questa finestra li elenca in qualsiasi momento.</p>
<ul>
<li><b>Mostra differenze</b> (o doppio clic): le proprie righe in rosso, quelle nuove in
verde.</li>
<li><b>Unisci...</b>: per ogni modifica scegliere <i>Mantieni le mie</i>, <i>Accetta la
nuova</i> o <i>Mantieni entrambe</i>; la scheda <b>Risultato</b> mostra il file unito e si
può ancora modificare. Il salvataggio conserva il file attuale come
<tt>&lt;file&gt;.orig</tt> ed elimina il file .new. I file che solo root può leggere vengono
letti con privilegi di amministratore, dopo averlo chiesto.</li>
<li><b>Usa nuovo file</b>: la nuova versione sostituisce quella attuale (conservata come
<tt>&lt;file&gt;.orig</tt>).</li>
<li><b>Elimina nuovo file</b>: mantenere quello attuale e scartare quello nuovo.</li>
</ul>
<p>I file lasciati stare restano in sospeso. Come con slackpkg, i file degli account
(passwd, shadow, group, gshadow) e la configurazione di rete non vengono mai offerti.</p>
<p>Prima di usare o eliminare la nuova versione delle impostazioni di un gestore di
pacchetti (slackpkg.conf, mirrors, slackpkgplus.conf, le blacklist, sbopkg.conf,
slapt-getrc, slapt-srcrc), Silk avvisa: un nuovo file mirrors di solito non ha nessun
mirror attivo, e slackpkg 16 non funziona con uno slackpkg.conf superato. <b>Unisci...</b>
mantiene le impostazioni personali.</p>
)"},
        {"File > Librerie mancanti", R"(
<h2>Librerie mancanti (F7)</h2>
<p>Elenca i programmi e le librerie installati che hanno bisogno di una libreria condivisa
che nulla nel sistema fornisce, e che quindi non si avviano o non si caricano. Succede quando
una libreria viene aggiornata a una nuova versione (i programmi compilati con la vecchia
vanno ricompilati) o quando un pacchetto viene rimosso. I pacchetti di Slackware stesso non
registrano le loro dipendenze; questo controllo trova quelle mancanti partendo dai programmi
stessi.</p>
<p><b>Cosa fare</b> dice come risolvere ciascuna:</p>
<ul>
<li><b>installare</b> un pacchetto: un pacchetto di Slackware non installato contiene la
libreria (secondo gli elenchi di file di slackpkg, scaricati da <tt>slackpkg update</tt>);</li>
<li><b>aggiornare o reinstallare</b> un pacchetto: è installato, ma in una versione senza la
libreria;</li>
<li><b>ricompilare</b> il pacchetto: è installata una versione più recente della libreria;
ricompilarlo, p. es. dalla scheda Cerca o dall'albero delle dipendenze;</li>
<li><b>non è in Slackware</b>: potrebbe provenire da uno SlackBuild.</li>
</ul>
<p>Plugin e moduli (file fuori dalle cartelle di programmi e librerie) falliscono solo quando
vengono usati, e i programmi impacchettati in <tt>/opt</tt> ne hanno spesso alcuni per
funzioni opzionali; sono nascosti a meno che <b>Mostra plugin e moduli</b> sia spuntato.
Fare clic sul titolo di una colonna per ordinare in base a essa; un altro clic inverte
l'ordine. Fare clic destro su un pacchetto (o doppio clic, oppure selezionarlo e premere
Invio) per aprirne le informazioni. La finestra non blocca la finestra principale.</p>
<p>Dopo ogni installazione, aggiornamento o rimozione Silk esegue da sé questo controllo e
avvisa nel registro dei programmi e delle librerie che hanno bisogno di una libreria
mancante. La stessa analisi dice quali pacchetti installati usano le librerie di ciascun
pacchetto e da quali pacchetti vengono le librerie di ciascuno: le schede <b>Richiesto da</b> e <b>Richiede</b> delle informazioni sul pacchetto e l'avviso prima di una rimozione vengono da essa. Nel terminale,
<tt>silk libs</tt> esegue questo controllo e <tt>silk r</tt> avvisa e chiede prima di
rimuovere un pacchetto le cui librerie sono in uso. Vengono controllate solo le librerie
condivise: i programmi chiamati dagli script, i moduli Perl o Python e i file di dati no.</p>
)"},
        {"Menu Aiuto", R"(
<h2>Aiuto</h2>
<ul>
<li><b>Usare Silk</b> (F1): questo aiuto.</li>
<li><b>Informazioni su Silk</b>: versione, i gestori di pacchetti trovati e le versioni con
cui Silk è stato testato, riconoscimenti e licenza.</li>
</ul>
<p>Se un gestore di pacchetti ha una versione diversa da quella con cui Silk è stato testato,
il registro lo dice all'avvio di Silk: il suo output potrebbe essere cambiato.</p>
)"},
        {"Area di notifica", R"(
<h2>Area di notifica</h2>
<p>Con <b>Mostra un'icona nell'area di notifica</b> (Preferenze), Silk tiene un'icona
nell'area di notifica del desktop (KDE Plasma, XFCE): il logo finché non ci sono
aggiornamenti, il logo con uno smoking rosso quando l'elenco degli Aggiornamenti ne
contiene.</p>
<ul>
<li>Il suo menu dice quanti aggiornamenti ci sono e quanti sono correzioni di sicurezza (o
che un controllo è in corso o è fallito),
e ha <b>Apri Silk</b>, <b>Controlla aggiornamenti</b> (in background: la finestra non si
apre) ed <b>Esci</b>.</li>
<li>Chiudere la finestra principale la nasconde soltanto; Silk continua nell'area di
notifica. <b>Esci</b> nel menu dell'area di notifica, o File &gt; Esci (Ctrl+Q), lo
termina.</li>
<li><b>Controlla gli aggiornamenti automaticamente, ogni N ore</b> (da 1 a 40): Silk aggiorna i
dati dei repository ed elenca gli aggiornamenti di ogni strumento abilitato, come fa
<b>Controlla aggiornamenti</b>, senza aprire la finestra. Conta dall'ultimo controllo, anche
dopo un riavvio, e aspetta due minuti dopo l'avvio di Silk. Salta un turno mentre Silk è
occupato o mentre ci sono righe spuntate nell'elenco degli Aggiornamenti.</li>
<li>I controlli in background non richiedono password: polkit consente all'utente seduto al
computer di avviare un programma di supporto ridotto che può solo aggiornare gli elenchi di
pacchetti ed elencare gli aggiornamenti, mai installare, rimuovere o modificare file. Ciò
richiede Silk installato in /usr con la sua politica polkit; altrimenti il registro dice
perché il controllo non può essere eseguito. Installare o aggiornare chiede comunque la
password.</li>
<li><b>Avvia Silk all'accesso</b> aggiunge Silk all'avvio automatico del desktop
(<tt>~/.config/autostart/silk.desktop</tt>). Con l'icona nell'area di notifica, Silk si avvia
nell'area di notifica; senza, si apre la finestra principale.</li>
<li>Dove il desktop non ha un'area di notifica, l'opzione è disattivata.</li>
<li>Viene eseguito un solo Silk alla volta: avviare di nuovo Silk (dal menu, per esempio)
mostra la finestra del Silk in esecuzione, che sia nell'area di notifica, ridotta a icona
o dietro altre finestre, e il nuovo esce. Avviato all'accesso mentre un altro Silk è in
esecuzione, esce senza dire nulla.</li>
</ul>
)"},
        {"Modalità terminale", R"(
<h2>Modalità terminale</h2>
<p>Con argomenti, Silk funziona solo nel terminale:
<tt>silk command [options] [programs]</tt>. Gli strumenti vengono eseguiti nel terminale
(tramite sudo quando non si è root), quindi alle loro domande si può rispondere come al
solito.</p>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><tt>u</tt>, <tt>update</tt></td><td>aggiornare gli elenchi di pacchetti e aggiornare il sistema</td></tr>
<tr><td><tt>s</tt>, <tt>search</tt></td><td>cercare pacchetti e SlackBuild</td></tr>
<tr><td><tt>b</tt>, <tt>build</tt></td><td>scaricare pacchetti / compilare SlackBuild</td></tr>
<tr><td><tt>i</tt>, <tt>install</tt></td><td>installare pacchetti / compilare e installare SlackBuild</td></tr>
<tr><td><tt>c</tt>, <tt>clean</tt></td><td>pulire le cache (mostra la loro dimensione e chiede)</td></tr>
<tr><td><tt>r</tt>, <tt>remove</tt></td><td>rimuovere pacchetti con removepkg, una volta; con
<tt>-[1-4]</tt>, tramite quegli strumenti</td></tr>
<tr><td><tt>l</tt>, <tt>list</tt></td><td>elencare pacchetti</td></tr>
<tr><td><tt>info</tt></td><td>dettagli dei pacchetti installati (senza root)</td></tr>
<tr><td><tt>libs</tt></td><td>programmi e librerie che hanno bisogno di una libreria condivisa mancante, e
cosa risolverebbe (senza root; <tt>-p</tt> anche i plugin)</td></tr>
<tr><td><tt>changelog</tt></td><td>le voci del ChangeLog più recenti della versione installata,
segnando le correzioni di sicurezza (senza root; dall'ultimo aggiornamento degli strumenti)</td></tr>
</table>
<p>Opzioni: <tt>-y</tt> non chiedere; <tt>--force</tt> eseguire anche mentre un altro
strumento di pacchetti è al lavoro (altrimenti Silk lo elenca e si ferma); <tt>-1</tt> ... <tt>-4</tt> quali strumenti eseguire e in
quale ordine (p. es. <tt>silk u -31</tt>); <tt>-f</tt> o <tt>--files</tt> con info, elencare anche
i file; <tt>-p</tt> o <tt>--plugins</tt> con libs, anche plugin e moduli;
<tt>-h</tt> o <tt>--help</tt> mostra tutto questo e la numerazione attuale degli strumenti;
<tt>--version</tt> mostra la versione.</p>
<p><tt>remove</tt> elenca anche i pacchetti SlackBuild di cui avevano bisogno solo quelli
rimossi (come fa la finestra) e il comando per rimuoverli; restano installati.</p>
<p>Prima di <tt>update</tt>, <tt>install</tt> e <tt>build</tt>, Silk controlla lo spazio libero
su disco come fa la finestra e chiede se iniziare quando è poco; <tt>-y</tt> o
<tt>--force</tt> iniziano dopo l'avviso, e senza un terminale per chiedere si ferma.</p>
<p>Pacchetti trattenuti: <tt>update</tt> esclude dall'aggiornamento di sbopkg i pacchetti
trattenuti nell'elenco proprio di Silk. slackpkg, slapt-get e slapt-src lì aggiornano tutto
ciò che offrono (Silk lo dice quando ci sono pacchetti trattenuti); slackpkg, slapt-get e
sbopkg seguono i propri elenchi, che anche <b>Trattieni selezionati</b> riempie.</p>
)"},
        {"Registro attività e problemi", R"(
<h2>Registro attività</h2>
<p>Silk registra ciò che fa in <tt>~/.local/state/silk/silk.log</tt>: le versioni del sistema
e degli strumenti all'avvio, le azioni e le risposte dell'utente, ogni comando, il suo output e il
codice di uscita, e i controlli successivi. Solo l'utente può leggerlo. Quando supera i 4 MB
viene rinominato <tt>silk.log.1</tt> (fino a <tt>.5</tt>; il più vecchio viene
eliminato).</p>
<p><b>Se qualcosa va storto</b>, annotare più o meno quando è successo: il registro mostra
esattamente cosa è stato fatto e cosa hanno risposto gli strumenti. Avviare Silk con il
proprio utente normale (non come root), così che il registro sia quello della propria
cartella home.</p>
)"},
    };
    return topics;
}

} // namespace silk
