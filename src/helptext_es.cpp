// The help text in Spanish: a translation of helptext.cpp, topic by topic.
// Keep it in step with the English text.
#include "helptext.h"

namespace silk {

const std::vector<HelpTopic>& helpTopicsEs() {
    static const std::vector<HelpTopic> topics = {
        {"Visión general", R"(
<h2>Usar Silk</h2>
<p>Silk es una interfaz para los gestores de paquetes de Slackware <b>slapt-get</b>,
<b>slapt-src</b>, <b>sbopkg</b> y <b>slackpkg</b>. Ejecuta por usted los que están
activados, muestra sus resultados en listas y le permite marcar qué actualizar, instalar o
eliminar.</p>
<ul>
<li>Iniciado sin argumentos, Silk abre esta ventana. Con argumentos
(<tt>silk u</tt>, <tt>silk s name</tt> ...) funciona solo en el terminal; vea
<i>Modo terminal</i>.</li>
<li>La ventana se ejecuta con su usuario. La primera vez que un gestor de paquetes tiene que
ejecutarse, Silk pide una vez la contraseña de administrador e inicia un pequeño asistente
que se ejecuta como root y solo acepta un conjunto fijo de acciones.</li>
<li>Después de cada instalación, actualización o eliminación, Silk comprueba por sí mismo
los paquetes instalados y le avisa si algo no se completó.</li>
<li>Todo lo que hace Silk queda guardado en el registro de actividad; vea
<i>Registro de actividad y problemas</i>.</li>
</ul>
<p>Elija un tema a la izquierda.</p>
)"},
        {"Pestaña Slackware", R"(
<h2>Slackware</h2>
<p>Todos los paquetes de la versión de Slackware: las series principales, <i>extra</i>,
<i>pasture</i> y <i>testing</i>, con la versión más nueva de <i>patches</i>.</p>
<ul>
<li><b>Serie</b>: mostrar solo una serie.</li>
<li><b>Solo paquetes no instalados</b> (marcado por defecto): ocultar lo que está instalado y
al día. Desmárquelo para ver la versión completa.</li>
<li><b>Filtro</b>: mostrar solo los nombres o descripciones que contienen el texto.</li>
<li>La columna Estado dice <i>no instalado</i>, <i>instalado</i> o <i>versión más antigua
instalada</i>.</li>
<li><b>Instalar seleccionados</b> usa slackpkg o slapt-get, el que vaya primero entre las
herramientas activadas; la nota encima de la lista dice cuál. Un paquete instalado en la
versión listada se reinstala (desmarque <b>Solo paquetes no instalados</b> para verlo).</li>
<li><b>Retener seleccionados</b> y <b>Retenidos...</b>: impedir que se actualicen paquetes,
como en la <i>Pestaña Actualizaciones</i>. Un paquete se retiene en la lista de Silk y tanto
en la <tt>blacklist</tt> de slackpkg como en el <tt>EXCLUDE=</tt> de slapt-get (los que estén
activados), sea cual sea el que lo instala.</li>
</ul>
<p>La lista viene de las listas de paquetes que descarga slackpkg (o slapt-get). Si la
pestaña dice que no se encontró, busque actualizaciones una vez con uno de ellos
activado.</p>
)"},
        {"Pestaña Actualizaciones", R"(
<h2>Actualizaciones</h2>
<p>Silk se abre en esta pestaña.</p>
<ul>
<li><b>Buscar actualizaciones</b> pregunta a cada gestor de paquetes activado, en el orden
establecido en Preferencias, qué paquetes instalados tienen versiones más nuevas.</li>
<li><b>Actualizar primero los datos de los repositorios</b>: descargar las listas de paquetes
de las herramientas antes de buscar (recomendado; desmárquelo para buscar rápidamente con
las listas que ya tiene).</li>
<li>A la derecha de la barra de estado: <b>Datos actualizados hace 2 horas</b> (la actualización más antigua de las herramientas activadas),
o <b>Estado de las réplicas: 1 aviso</b> en ámbar. Deje el ratón encima para ver la réplica
de cada herramienta, cuándo se actualizaron sus datos y la fecha de la entrada más reciente
de su ChangeLog, y los avisos: una réplica que una actualización no pudo alcanzar, datos sin
actualizar desde hace 7 días o más, o una réplica de Slackware atrasada (la entrada más
reciente de su ChangeLog es más antigua que la de otra fuente de la misma versión, p. ej. la
fuente OFFICIAL de slapt-get, aunque se actualizó más de un día después). Haga clic para escribir lo mismo en el registro. Los avisos también van al registro después de cada búsqueda.
Silk no contacta con ningún servidor para esto: lee lo que las herramientas descargaron.
sbopkg conserva las fechas de los archivos del servidor, así que la hora de su
actualización solo se conoce cuando Silk lo ha actualizado.</li>
<li>Cada fila es una actualización ofrecida por una herramienta, en el color de la
herramienta. El mismo paquete puede aparecer dos veces cuando dos herramientas lo ofrecen;
actualícelo con una de ellas y la otra fila desaparece.</li>
<li>Marque las que quiera y pulse <b>Actualizar seleccionados</b>. Silk pregunta primero; vea
<i>Instalar, actualizar, eliminar</i>.</li>
<li>Un pequeño triángulo amarillo con un signo de exclamación entre la casilla y el nombre:
el ChangeLog del paquete marca un cambio
posterior a la versión instalada como corrección de seguridad (<tt>(* Security fix *)</tt>).
El recuento encima de la lista dice cuántas hay. Haga clic derecho en la fila para leer los
cambios en la pestaña <b>Changelog</b> (vea <i>Información del paquete</i>).</li>
<li><b>Retener seleccionados</b> retiene los paquetes marcados: Silk los añade a su propia
lista (<tt>~/.config/silk-held</tt>) y deja de ofrecerlos o actualizarlos, sea cual sea la
herramienta, slapt-src incluido. Una fila de slackpkg, slapt-get o sbopkg también se añade
a la lista propia de esa herramienta (la <tt>/etc/slackpkg/blacklist</tt> de slackpkg, el
<tt>EXCLUDE=</tt> de slapt-get en <tt>slapt-getrc</tt>, la <tt>/etc/sbopkg/blacklist</tt> de
sbopkg), para que la herramienta también lo deje fuera en el terminal. <b>Retenidos...</b>
lista los paquetes retenidos y dónde está retenido cada uno; marque los que quiera liberar
(de todas las listas) y busque actualizaciones de nuevo para verlos. Los patrones de las
listas de las herramientas (p. ej. <tt>kernel-.*</tt>) se editan en <i>Archivo &gt;
Configuración de herramientas</i>. Los dos botones están también en las pestañas
<i>Slackware</i>, <i>Buscar &amp; instalar</i> e <i>Instalados</i>.</li>
</ul>
<p>Los ChangeLogs son los que las herramientas descargan cuando se actualizan: el de slackpkg
(y de los repositorios de slackpkg+), el de slapt-get y el de sbopkg. slapt-src no guarda
ninguno, así que sus actualizaciones no tienen changelog. El ChangeLog de SlackBuilds.org no
marca correcciones de seguridad, así que las actualizaciones de sbopkg nunca se marcan.</p>
<p>La columna <b>Serie / Categoría</b> muestra la serie de Slackware (a, ap, kde, ...) de los
paquetes del propio Slackware y la categoría de SlackBuilds.org (audio, games, system, ...)
de los SlackBuilds: las filas de sbopkg y slapt-src, y los paquetes instalados compilados por
un script de SBo (etiqueta de compilación <tt>_SBo</tt>). Las categorías vienen de las copias
del repositorio de sbopkg y slapt-src. Los demás paquetes no tienen ninguna de las dos. Las
pestañas Buscar &amp; instalar e Instalados tienen la misma columna.</p>
<p>La columna <b>Descripción</b> muestra la descripción corta del paquete, como en las
pestañas Slackware y Buscar &amp; instalar. Un paquete que es nuevo en lugar de una
actualización (los paquetes nuevos de slackpkg) tiene la columna <b>Instalado</b> vacía.</p>
)"},
        {"Pestaña Buscar & instalar", R"(
<h2>Buscar &amp; instalar</h2>
<ul>
<li>Escriba un nombre (letras, dígitos y <tt>. _ + -</tt>) y pulse <b>Intro</b> o
<b>Buscar</b>. Se buscan todos los gestores de paquetes activados.</li>
<li>Las filas muestran la herramienta, la versión ofrecida, la versión instalada (si la hay)
y una descripción. En los SlackBuilds la versión ofrecida se da completa, con arquitectura,
compilación y etiqueta (p. ej. <tt>1.5.5-x86_64-1_SBo</tt>), como la instalada, para poder
comparar las dos.</li>
<li>Marque paquetes y pulse <b>Instalar seleccionados</b>. Los paquetes marcados en
búsquedas anteriores se quedan marcados en la lista, para que una sola instalación reúna
varias búsquedas. Un paquete ya instalado se
actualiza cuando se ofrece una versión más nueva; uno de slackpkg o slapt-get instalado en la
misma versión se reinstala (<tt>slackpkg reinstall</tt>,
<tt>slapt-get --install --reinstall</tt>).</li>
<li><b>Retener seleccionados</b> y <b>Retenidos...</b>: impedir que se actualicen paquetes,
como en la <i>Pestaña Actualizaciones</i>.</li>
</ul>
<p>Un paquete de SlackBuilds.org normalmente puede compilarse con slapt-src o con sbopkg: la
columna Herramienta dice qué fila es cuál.</p>
)"},
        {"Pestaña Instalados", R"(
<h2>Instalados</h2>
<ul>
<li>Todos los paquetes instalados, con versión, origen (Slackware, SlackBuilds.org, ...),
serie o categoría (vea <i>Pestaña Actualizaciones</i>) y descripción. La descripción es la
que trae el propio paquete, así que sus propias compilaciones también tienen la suya.</li>
<li><b>Serie</b>: mostrar solo una serie de Slackware. <b>Categoría</b>: mostrar solo una
categoría de SlackBuilds.org, u <i>(otros)</i>: los paquetes que no tienen ni serie ni
categoría, como los paquetes de terceros y sus propias compilaciones. Elegir un valor en uno
pone el otro de nuevo en <i>Todas</i>.</li>
<li><b>Filtro</b>: escriba parte de un nombre, descripción, origen, serie o categoría
(p. ej. <tt>kde</tt>, <tt>games</tt>, <tt>editor</tt>).</li>
<li><b>Recargar</b>: leer la lista de nuevo (Silk también lo hace después de cada
cambio).</li>
<li>Marque paquetes y pulse <b>Eliminar seleccionados</b>. Silk avisa cuando otros paquetes
instalados necesitan lo que está eliminando.</li>
<li><b>Retener seleccionados</b> y <b>Retenidos...</b>: impedir que se actualicen paquetes,
como en la <i>Pestaña Actualizaciones</i>. Los paquetes instalados se retienen en la lista
propia de Silk, sea cual sea la herramienta que los instaló.</li>
</ul>
)"},
        {"Listas: ratón y teclas", R"(
<h2>Trabajar con las listas</h2>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><b>Hacer clic en una casilla</b></td><td>marcar o desmarcar el paquete</td></tr>
<tr><td><b>Doble clic en una fila</b></td><td>marcarla o desmarcarla (en las listas de la
ventana principal; en las listas de las ventanas de información del paquete y de
Bibliotecas que faltan abre la información del paquete)</td></tr>
<tr><td><b>Espacio</b> o <b>Intro</b></td><td>marcar las filas seleccionadas (seleccione
varias con Mayús + flechas o Mayús + clic); si ya están todas marcadas, desmarcarlas</td></tr>
<tr><td><b>Mayús + clic</b></td><td>marcar (o desmarcar) todas las filas desde la última en
que hizo clic hasta esta</td></tr>
<tr><td><b>Clic derecho en un paquete</b>, o la tecla <b>Menú</b> (Mayús + F10)</td><td>abrir su
información (vea <i>Información del paquete</i>); funciona en todas las listas de
paquetes</td></tr>
<tr><td><b>Hacer clic en el título de una columna</b></td><td>ordenar por esa columna; haga
clic de nuevo para invertir</td></tr>
<tr><td><b>Seleccionar todos / No seleccionar ninguno</b></td><td>marcar todas las filas que muestran
los filtros, o desmarcar todas las filas marcadas</td></tr>
<tr><td><b>Ctrl + A</b></td><td>marcar todas las filas que muestran los filtros, como hace <b>Seleccionar
todos</b>, y resaltarlas (Espacio las desmarca entonces todas)</td></tr>
<tr><td><b>Ctrl + Mayús + A</b></td><td>desmarcar todas las filas marcadas, como hace <b>No
seleccionar ninguno</b></td></tr>
<tr><td><b>Alt + 1</b> ... <b>Alt + 4</b></td><td>mostrar la pestaña Slackware,
Actualizaciones, Buscar &amp; instalar o Instalados</td></tr>
</table>
<p>Un paquete marcado se queda siempre en la lista, sea cual sea el filtro, la elección de
Serie o Categoría o la búsqueda: marque paquetes, cambie el filtro (o busque de nuevo),
marque más y actúe sobre todos a la vez. Un paquete que desmarque y que los filtros
ocultarían sigue a la vista hasta que cambien.</p>
<p>Los colores de las filas indican qué gestor de paquetes las ofreció; se establecen en
Preferencias.</p>
)"},
        {"Instalar, actualizar, eliminar", R"(
<h2>Antes y después de un cambio</h2>
<p>Pulsar <b>Instalar</b>, <b>Actualizar</b> o <b>Eliminar seleccionados</b> abre una
confirmación con la lista de los paquetes. No ocurre nada hasta que responda <b>Sí</b>. Haga
clic derecho en un paquete de la lista (o pulse la tecla Menú) para ver su información; esa
ventana se queda encima hasta que la cierre.</p>
<p>Antes de eso, Silk comprueba el espacio libre en disco donde escribirán las herramientas:
sus directorios de descargas, los directorios de compilación de los SlackBuilds (el
<tt>TMP</tt> de sbopkg, p. ej. <tt>/tmp/SBo</tt>, y el <tt>BUILDDIR</tt> de slapt-src), las
fuentes y los paquetes compilados de sbopkg, y <tt>/</tt>, donde se instalan los paquetes.
Cuando un sistema de archivos tiene menos de 5 GB libres y en él se compilan SlackBuilds, o
menos de 1 GB en otro caso, Silk dice cuál y pregunta: <b>Cancelar</b> (libere algo de
espacio, p. ej. con <i>Archivo &gt; Limpiar cachés</i>) o <b>Empezar de todos modos</b> (no
hay problema cuando los paquetes son pequeños).</p>
<ul>
<li><i>Los paquetes en cursiva</i> los añaden las herramientas: dependencias que también se
instalarán o compilarán, u otros paquetes que slapt-get actualiza por el camino. Silk los
encuentra preguntando primero a las herramientas (slapt-get y slapt-src) o leyendo por sí
mismo los requisitos de los SlackBuilds (sbopkg, que no gestiona dependencias).</li>
<li>Avisos en naranja: paquetes que slapt-get <b>eliminaría</b> por conflictos, problemas
comunicados por las herramientas y, al eliminar, paquetes instalados que necesitan lo que
elimina: los que lo declaran (SlackBuilds, paquetes de slapt-get) y aquellos cuyos programas
o bibliotecas usan sus bibliotecas compartidas, lo que también abarca los paquetes del
propio Slackware. Una biblioteca que otro paquete instalado también proporciona no
cuenta.</li>
<li>Las dependencias de SlackBuilds que faltan (sbopkg, slapt-src) tienen una casilla y están
marcadas: desmarque una para <b>omitirla</b>, p. ej. cuando otro paquete ya proporciona lo
que ella da (<tt>nodejs24-bin</tt> en lugar de <tt>nodejs22</tt>). Silk muestra en naranja lo
que no se compilará; la compilación puede fallar sin ello. A slapt-src se le indica entonces
que no busque dependencias (<tt>-n</tt>), y Silk le da las que siguen marcadas.</li>
<li>Los SlackBuilds (sbopkg, slapt-src) se listan y compilan en <b>orden de
dependencias</b>: cada uno después de los paquetes que necesita entre los que se van a
compilar, también a través de otros (si A necesita B y B necesita C y D, seleccionar A, B, C
y D compila C, D, B, A). Los paquetes que no dependen unos de otros mantienen el orden de la
lista.</li>
<li>Al eliminar, los paquetes SlackBuild que <b>solo necesita lo que elimina</b> se listan en
cursiva, <b>desmarcados</b>, p. ej. <i>gtest (ya no necesario, requerido por: 2geom)</i>:
marque uno para eliminarlo también. Silk sigue los requisitos de los SlackBuilds
(<tt>REQUIRES</tt>) de lo que elimina, directamente y a través de otros, y ofrece los
paquetes <tt>_SBo</tt> instalados que nada más instalado necesita y cuyas bibliotecas
compartidas no usa ningún otro programa instalado. Los paquetes del propio Slackware nunca se
ofrecen. Si marca uno que necesita otro paquete listado mientras este se queda, Silk lo
conserva y lo dice en naranja. Límites: Slackware no registra por qué se instaló un paquete,
así que puede ofrecerse una dependencia que usted también usa directamente, o que solo se
necesita para compilar (se vuelve a necesitar en la próxima actualización); los módulos
Python o Perl que importa un script no se ven; las dependencias opcionales
(<tt>%README%</tt>) nunca se siguen. Por eso empiezan desmarcados.</li>
<li><b>Árbol de dependencias...</b> (para SlackBuilds) muestra todas las dependencias de abajo
arriba: cada paquete después de los que necesita, que es el orden de compilación. Las que
faltan están marcadas: desmarque una para omitirla. Marque instaladas para
<b>recompilarlas</b> también. Haga clic derecho en un paquete (o pulse la tecla Menú) para
ver su información, como en la confirmación.</li>
</ul>
<h2>Otra herramienta de paquetes trabajando</h2>
<p>Antes de una búsqueda de actualizaciones, una instalación, una actualización o una
eliminación, Silk busca una herramienta de paquetes que ya se esté ejecutando fuera de Silk
(slackpkg, sbopkg, slapt-get, slapt-src, installpkg, upgradepkg, removepkg, pkgtool) y un
archivo de bloqueo que slackpkg haya dejado en <tt>/var/lock</tt>. Dos herramientas que
cambian paquetes a la vez pueden dejar la base de datos de paquetes inconsistente, así que
Silk las lista y pregunta: <b>Cancelar</b> (la opción por defecto) o <b>Ejecutar de todos
modos</b>. Las búsquedas y los comandos de solo lectura de las herramientas no cuentan. Una
búsqueda en segundo plano espera y lo intenta de nuevo una hora después. slackpkg no se
ejecuta mientras exista su archivo de bloqueo; si no hay ningún slackpkg ejecutándose, borre
el archivo como root.</p>
<p>Mientras se ejecuta un gestor de paquetes, el registro de abajo muestra su salida y
<b>Cancelar</b> lo detiene (Silk avisa de que interrumpir una instalación puede dejar un
paquete a medio instalar).</p>
<p>Cuando el propio slackpkg está entre las actualizaciones, Silk lo actualiza primero,
solo, y refresca sus datos de paquetes antes que los demás: un slackpkg nuevo puede
guardar sus datos de otra forma. Si trae un slackpkg.conf (o slackpkgplus.conf) nuevo, sus
demás paquetes esperan: combine el archivo .new y luego busque actualizaciones de
nuevo.</p>
<p>Después Silk comprueba los paquetes instalados: el registro dice <i>Verificado: las ...
operaciones se completaron</i>, o un mensaje lista lo que no se completó. Si se actualizó un
kernel o se instalaron nuevos archivos de configuración (.new), Silk se lo dice.</p>
)"},
        {"Información del paquete", R"(
<h2>Información del paquete</h2>
<p>Haga <b>clic derecho</b> en un paquete instalado de cualquier lista, o selecciónelo y
pulse la tecla <b>Menú</b> (Mayús + F10). Cada paquete se abre en una ventana propia, que no
bloquea la ventana principal. Muestra la versión, arquitectura, compilación y origen del
paquete, la fecha de instalación, el tamaño, la serie o categoría y desde dónde se instaló,
y estas pestañas:</p>
<ul>
<li><b>Descripción</b>: se puede hacer clic en los enlaces.</li>
<li><b>Archivos</b>: todos los archivos del paquete; escriba en el filtro para encontrar
uno.</li>
<li><b>Script de instalación</b>: el doinst.sh del paquete, cuando tiene uno.</li>
<li><b>Historial</b>: versiones anteriores, cuándo se instaló cada una y cuándo se actualizó
o eliminó.</li>
<li><b>Changelog</b>: las entradas del ChangeLog más nuevas que la versión instalada, de la más
reciente a la más antigua, con las correcciones de seguridad marcadas; se puede hacer clic en
los enlaces. Aparece para una actualización y para cualquier paquete con entradas más nuevas
en su ChangeLog (el de Slackware, el de slackpkg+ o el de SlackBuilds.org, según su etiqueta
de compilación).</li>
<li><b>Requerido por</b>: los paquetes que dependen de este. Dos fuentes: lo que declaran los
SlackBuilds y los paquetes de terceros (directamente o a través de otros) y, marcados como
<i>biblioteca compartida</i>, los paquetes instalados cuyos programas o bibliotecas usan las
bibliotecas compartidas de este paquete. Los paquetes del propio Slackware no declaran
dependencias, así que para ellos cuenta el segundo tipo. Por defecto solo los paquetes
instalados (son los afectados si lo elimina); desmarque <i>Solo paquetes instalados</i> para
ver todos los declarados en los repositorios.</li>
<li><b>Necesita</b>: al revés, lo que necesita este paquete, en dos partes.
<i>Dependencias declaradas</i>: lo que declara su SlackBuild (REQUIRES) o paquete de
slapt-get, directamente o a través de otros; las no instaladas aparecen en gris (las
alternativas de slapt-get, <i>a | b</i>, se listan todas, así que una de ellas puede
estarlo). <i>Bibliotecas compartidas</i>: los paquetes instalados que proporcionan las
bibliotecas que usan sus programas y bibliotecas y, primero y en naranja, cualquier
biblioteca que nada proporciona, con lo que lo resolvería.</li>
</ul>
<p>En <b>Requerido por</b> y <b>Necesita</b>, haga clic derecho en un paquete instalado (o
doble clic, o selecciónelo y pulse Intro) para abrir su información en una ventana nueva, en
la misma pestaña, un poco más abajo y a la derecha. Puede haber varias ventanas abiertas a la
vez, y la ventana principal sigue pudiendo usarse; un paquete ya abierto se trae al frente en
su lugar. <b>Cerrar</b> o Escape cierra una ventana. Una ventana muestra los paquetes como
estaban cuando se abrió. Haga clic en el título de una columna para ordenar por ella; haga
clic de nuevo para invertir el orden.</p>
)"},
        {"Registro y progreso", R"(
<h2>El registro de abajo</h2>
<ul>
<li>Muestra cada comando (en el color de la herramienta) y su salida, las notas de Silk en
gris, los avisos en naranja y los errores en rojo.</li>
<li>El texto junto a la barra de progreso muestra lo que se está ejecutando, incluido el
progreso de las descargas y las compilaciones.</li>
<li><b>Cancelar</b> detiene el gestor de paquetes en ejecución; <b>Borrar registro</b> vacía
el panel (el registro de actividad lo guarda todo).</li>
<li><b>Ctrl + rueda del ratón</b> sobre el registro cambia su tamaño de letra (también en
Preferencias).</li>
<li>Arrastre la barra entre las listas y el registro para dar más espacio a uno u otro.</li>
</ul>
)"},
        {"Archivo > Preferencias", R"(
<h2>Preferencias (F2)</h2>
<ul>
<li><b>Gestores de paquetes</b>: marque los que quiera usar; seleccione uno y use los botones
<b>Arriba</b> y <b>Abajo</b> para establecer el orden en que se ejecutan. Las herramientas no instaladas se marcan; la barra de
estado marca las herramientas activadas que faltan.</li>
<li><b>Colores</b>: el color de cada herramienta en las listas y el registro;
<b>Colores predeterminados</b> los restablece.</li>
<li><b>Registro</b>: el tamaño de letra del registro (de 6 a 24 puntos).</li>
<li><b>Modo oscuro</b>: texto claro sobre fondo oscuro, usando la variante oscura del tema GTK
(cuando el tema tiene una) y del tema de iconos, para que los iconos sigan viéndose. Los
colores predeterminados de las herramientas cambian con él; los colores que haya elegido se
quedan.</li>
<li><b>Idioma</b>: el idioma de la ventana, de sus mensajes y de la bandeja:
<b>Predeterminado del sistema</b> sigue el idioma del escritorio (inglés cuando Silk no tiene
traducción para él), o elija Deutsch, English, Español, Français, Italiano o Português. Se
aplica cuando Silk se inicia de nuevo. Estas páginas de ayuda también lo siguen; el modo
terminal sigue
<tt>LANG</tt>.</li>
<li><b>Bandeja del sistema e inicio de sesión</b>: el icono en la bandeja, las búsquedas
automáticas de actualizaciones y el inicio de Silk al iniciar sesión (vea <i>Bandeja del
sistema</i>).</li>
<li><b>Compilación</b>: <b>Trabajos de compilación en paralelo</b> establece
<tt>MAKEFLAGS=-jN</tt> para los SlackBuilds que compilan sbopkg y slapt-src (hasta 256; el
diálogo dice cuántos procesadores tiene el ordenador), aquí y en el modo terminal.
Desmarcado, Silk no toca MAKEFLAGS. Un MAKEFLAGS establecido en el archivo de configuración
propio de una herramienta siempre prevalece: sbopkg lee <tt>/etc/sbopkg/sbopkg.conf</tt>
después del entorno.</li>
</ul>
<p>Las herramientas activadas se numeran en este orden; las opciones <tt>-1</tt> ...
<tt>-4</tt> del modo terminal usan estos números. Los ajustes se guardan en
<tt>~/.config/silk.conf</tt>.</p>
)"},
        {"Archivo > Configuración de herramientas", R"(
<h2>Configuración de herramientas (F3)</h2>
<p>Edite los archivos de configuración de los gestores de paquetes en /etc: slackpkg.conf,
mirrors y su blacklist y, cuando slackpkg+ está instalado, slackpkgplus.conf (sus
repositorios adicionales y sus prioridades); sbopkg.conf y su blacklist; slapt-getrc;
slapt-srcrc. Solo se listan los archivos de las herramientas activadas en Preferencias, en
el orden de las herramientas establecido allí.</p>
<ul>
<li>Elija un archivo a la izquierda (cada uno en el color de su herramienta, como se establece en Preferencias) y edítelo
a la derecha.</li>
<li><b>Guardar...</b> muestra sus cambios (líneas eliminadas en rojo, añadidas en verde) y
cualquier problema encontrado: ninguna o varias réplicas de slackpkg activadas, una línea
SOURCE que falta, un error de sintaxis del shell. No se escribe nada hasta que responda
Sí.</li>
<li>La versión anterior se guarda como <tt>&lt;file&gt;.silk.bak</tt>; el archivo queda
propiedad de root y sin permiso de escritura para otros usuarios.</li>
<li><b>Revertir</b> descarta sus cambios. <b>Corregir propietario</b> se activa cuando un
archivo no pertenece a root o pueden escribirlo otros, y lo corrige sin cambiar el
contenido.</li>
</ul>
)"},
        {"Archivo > Instalar gestores de paquetes", R"(
<h2>Instalar gestores de paquetes (F4)</h2>
<p>Instala los gestores de paquetes con los que trabaja Silk que aún no están en el
sistema.</p>
<ul>
<li><b>slackpkg</b>: el paquete del propio Slackware, para Slackware 15.0 o -current, se
descarga de mirrors.slackware.com y solo se instala si coincide con la suma de comprobación
incluida en Silk. Después active una réplica en /etc/slackpkg/mirrors (Archivo &gt;
Configuración de herramientas) y ejecute una vez <tt>slackpkg update gpg</tt> como
root.</li>
<li><b>sbopkg</b>: su paquete de publicación se descarga de github.com/sbopkg y solo se
instala si coincide con la suma de comprobación incluida en Silk.</li>
<li><b>slapt-get</b> y <b>slapt-src</b>: compilados e instalados con sbopkg a partir de sus
SlackBuilds de SlackBuilds.org. slapt-src necesita slapt-get, y ambos necesitan sbopkg, así
que elegir uno marca lo que necesita.</li>
<li>Silk lista los pasos y pregunta antes de empezar. Cada paso tiene que funcionar antes de
que se ejecute el siguiente. Un gestor instalado se activa en Preferencias.</li>
<li>Un slapt-get nuevo necesita una fuente de paquetes: compruebe SOURCE= en slapt-getrc
(Archivo &gt; Configuración de herramientas).</li>
</ul>
<p>La primera vez que Silk arranca, ofrece instalar slackpkg y sbopkg cuando faltan.</p>
)"},
        {"Archivo > Limpiar cachés", R"(
<h2>Limpiar cachés (F5)</h2>
<p>Los paquetes y fuentes descargados, y los directorios de compilación, solo vuelven a
necesitarse para reinstalar o recompilar. La lista muestra cada uno con su ubicación y
tamaño; los de las herramientas activadas que contienen algo están marcados.</p>
<ul>
<li><b>Limpiar seleccionados</b> pregunta primero, limpia y dice cuánto espacio se
liberó.</li>
<li><b>Actualizar tamaños</b> mide de nuevo.</li>
</ul>
<p>slapt-get y slapt-src usan su propio comando de limpieza (conservando sus listas de
paquetes). En los paquetes compilados de sbopkg en /tmp, solo se borran los paquetes
<tt>*_SBo</tt>, nunca nada más de /tmp.</p>
)"},
        {"Archivo > Archivos de configuración (.new)", R"(
<h2>Archivos de configuración (.new) (F6)</h2>
<p>Cuando un paquete trae una versión nueva de un archivo de configuración que usted cambió,
su archivo se conserva y el nuevo se instala al lado como <tt>&lt;file&gt;.new</tt>. Después
de una instalación así Silk ofrece revisarlos; esta ventana los lista en cualquier
momento.</p>
<ul>
<li><b>Mostrar diferencias</b> (o doble clic): sus líneas en rojo, las nuevas en
verde.</li>
<li><b>Combinar...</b>: para cada cambio elija <i>Conservar las mías</i>, <i>Tomar la nueva</i>
o <i>Conservar ambas</i>; la pestaña <b>Resultado</b> muestra el archivo combinado y todavía
puede editarse. Al guardar se conserva su archivo como <tt>&lt;file&gt;.orig</tt> y se borra
el archivo .new. Los archivos que solo root puede leer se leen con privilegios de
administrador, después de preguntar.</li>
<li><b>Usar archivo nuevo</b>: la versión nueva sustituye a la suya (guardada como
<tt>&lt;file&gt;.orig</tt>).</li>
<li><b>Borrar archivo nuevo</b>: conservar el suyo y descartar el nuevo.</li>
</ul>
<p>Los archivos que deje sin tocar quedan pendientes. Como con slackpkg, los archivos de
cuentas (passwd, shadow, group, gshadow) y la configuración de red nunca se ofrecen.</p>
<p>Antes de usar o eliminar la versión nueva de los ajustes de un gestor de paquetes
(slackpkg.conf, mirrors, slackpkgplus.conf, las blacklists, sbopkg.conf, slapt-getrc,
slapt-srcrc), Silk avisa: un archivo mirrors nuevo normalmente no tiene ninguna réplica
activada, y slackpkg 16 no se ejecuta con un slackpkg.conf desactualizado.
<b>Combinar...</b> conserva sus ajustes.</p>
)"},
        {"Archivo > Bibliotecas que faltan", R"(
<h2>Bibliotecas que faltan (F7)</h2>
<p>Lista los programas y bibliotecas instalados que necesitan una biblioteca compartida que
nada en el sistema proporciona, así que no arrancan o no se cargan. Esto ocurre cuando una
biblioteca se actualiza a una versión nueva (los programas compilados con la antigua tienen
que recompilarse) o cuando se elimina un paquete. Los paquetes del propio Slackware no
registran sus dependencias; esta comprobación encuentra las que faltan a partir de los
propios programas.</p>
<p><b>Qué hacer</b> dice cómo resolver cada una:</p>
<ul>
<li><b>instalar</b> un paquete: un paquete de Slackware no instalado tiene la biblioteca
(según las listas de archivos de slackpkg, descargadas por <tt>slackpkg update</tt>);</li>
<li><b>actualizar o reinstalar</b> un paquete: está instalado, pero en una versión sin la
biblioteca;</li>
<li><b>recompilar</b> el paquete: hay instalada una versión más nueva de la biblioteca;
recompílelo, p. ej. desde la pestaña Buscar o desde el árbol de dependencias;</li>
<li><b>no está en Slackware</b>: puede venir de un SlackBuild.</li>
</ul>
<p>Los complementos y módulos (archivos fuera de los directorios de programas y bibliotecas)
solo fallan cuando se usan, y los programas empaquetados en <tt>/opt</tt> a menudo tienen
algunos para funciones opcionales; están ocultos salvo que <b>Mostrar complementos y
módulos</b> esté marcado. Haga clic en el título de una columna para ordenar por ella; haga
clic de nuevo para invertir el orden. Haga clic derecho en un paquete (o doble clic, o
selecciónelo y pulse Intro) para abrir su información. La ventana no bloquea la ventana
principal.</p>
<p>Después de cada instalación, actualización o eliminación Silk hace esta comprobación por sí
mismo y avisa en el registro de los programas y bibliotecas que necesitan una biblioteca que
falta. El mismo análisis dice qué paquetes instalados usan las bibliotecas de cada paquete y
de qué paquetes vienen las bibliotecas de cada uno: las pestañas <b>Requerido por</b> y <b>Necesita</b> de la información del paquete y el aviso antes de una eliminación salen de él. En el terminal,
<tt>silk libs</tt> hace esta comprobación, y <tt>silk r</tt> avisa y pregunta antes de
eliminar un paquete cuyas bibliotecas están en uso. Solo se comprueban las bibliotecas
compartidas: los programas que llaman los scripts, los módulos de Perl o Python y los
archivos de datos no.</p>
)"},
        {"Menú Ayuda", R"(
<h2>Ayuda</h2>
<ul>
<li><b>Usar Silk</b> (F1): esta ayuda.</li>
<li><b>Acerca de Silk</b>: versión, los gestores de paquetes encontrados y las versiones con
las que se probó Silk, créditos y licencia.</li>
</ul>
<p>Si un gestor de paquetes tiene una versión distinta de aquella con la que se probó Silk,
el registro lo dice cuando Silk arranca: su salida podría haber cambiado.</p>
)"},
        {"Bandeja del sistema", R"(
<h2>Bandeja del sistema</h2>
<p>Con <b>Mostrar un icono en la bandeja del sistema</b> (Preferencias), Silk mantiene un icono
en la bandeja del escritorio (KDE Plasma, XFCE): el logotipo mientras no hay
actualizaciones, el logotipo con un esmoquin rojo cuando la lista de Actualizaciones tiene
actualizaciones.</p>
<ul>
<li>Su menú dice cuántas actualizaciones hay y cuántas son correcciones de seguridad (o que
una búsqueda está en curso o ha fallado),
y tiene <b>Abrir Silk</b>, <b>Buscar actualizaciones</b> (en segundo plano: la ventana no se
abre) y <b>Salir</b>.</li>
<li>Cerrar la ventana principal solo la oculta; Silk sigue en la bandeja. <b>Salir</b> en el
menú de la bandeja, o Archivo &gt; Salir (Ctrl+Q), lo termina.</li>
<li><b>Buscar actualizaciones automáticamente, cada N horas</b> (de 1 a 40): Silk actualiza
los datos de los repositorios y lista las actualizaciones de cada herramienta activada, como
hace <b>Buscar actualizaciones</b>, sin abrir la ventana. Cuenta desde la última búsqueda,
también después de reiniciar, y espera dos minutos después de que Silk arranque. Se salta un
turno mientras Silk está ocupado o mientras tenga filas marcadas en la lista de
Actualizaciones.</li>
<li>Las búsquedas en segundo plano no necesitan contraseña: polkit permite al usuario sentado
ante el ordenador iniciar un asistente reducido que solo puede actualizar las listas de
paquetes y listar actualizaciones, nunca instalar, eliminar ni cambiar archivos. Esto
requiere Silk instalado en /usr con su política de polkit; si no, el registro dice por qué
la búsqueda no puede ejecutarse. Instalar o actualizar sigue pidiendo la contraseña.</li>
<li><b>Iniciar Silk al iniciar sesión</b> añade Silk al inicio automático del escritorio
(<tt>~/.config/autostart/silk.desktop</tt>). Con el icono en la bandeja, Silk arranca en la
bandeja; sin él, se abre la ventana principal.</li>
<li>Donde el escritorio no tiene bandeja del sistema, la opción aparece desactivada.</li>
<li>Solo se ejecuta un Silk a la vez: iniciar Silk de nuevo (desde el menú, por ejemplo)
muestra la ventana del Silk en ejecución, esté en la bandeja, minimizada o detrás de otras
ventanas, y el nuevo sale. Iniciado al iniciar sesión mientras otro Silk se ejecuta, sale
sin decir nada.</li>
</ul>
)"},
        {"Modo terminal", R"(
<h2>Modo terminal</h2>
<p>Con argumentos, Silk funciona solo en el terminal:
<tt>silk command [options] [programs]</tt>. Las herramientas se ejecutan en el terminal (a
través de sudo cuando no es root), así que sus propias preguntas pueden responderse como de
costumbre.</p>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><tt>u</tt>, <tt>update</tt></td><td>actualizar las listas de paquetes y actualizar el sistema</td></tr>
<tr><td><tt>s</tt>, <tt>search</tt></td><td>buscar paquetes y SlackBuilds</td></tr>
<tr><td><tt>b</tt>, <tt>build</tt></td><td>descargar paquetes / compilar SlackBuilds</td></tr>
<tr><td><tt>i</tt>, <tt>install</tt></td><td>instalar paquetes / compilar e instalar SlackBuilds</td></tr>
<tr><td><tt>c</tt>, <tt>clean</tt></td><td>limpiar cachés (muestra su tamaño y pregunta)</td></tr>
<tr><td><tt>r</tt>, <tt>remove</tt></td><td>eliminar paquetes con removepkg, una vez; con
<tt>-[1-4]</tt>, a través de esas herramientas</td></tr>
<tr><td><tt>l</tt>, <tt>list</tt></td><td>listar paquetes</td></tr>
<tr><td><tt>info</tt></td><td>detalles de paquetes instalados (no necesita root)</td></tr>
<tr><td><tt>libs</tt></td><td>programas y bibliotecas que necesitan una biblioteca compartida que falta, y
lo que lo resolvería (no necesita root; <tt>-p</tt> también los complementos)</td></tr>
<tr><td><tt>changelog</tt></td><td>las entradas del ChangeLog más nuevas que la versión instalada,
marcando las correcciones de seguridad (no necesita root; de la última actualización de las herramientas)</td></tr>
</table>
<p>Opciones: <tt>-y</tt> no preguntar; <tt>--force</tt> ejecutar aunque otra herramienta de
paquetes esté trabajando (si no, Silk la lista y se detiene); <tt>-1</tt> ... <tt>-4</tt> qué herramientas ejecutar y en
qué orden (p. ej. <tt>silk u -31</tt>); <tt>-f</tt> o <tt>--files</tt> con info, listar también
los archivos; <tt>-p</tt> o <tt>--plugins</tt> con libs, también complementos y módulos;
<tt>-h</tt> o <tt>--help</tt> muestra todo esto y la numeración actual de las herramientas;
<tt>--version</tt> muestra la versión.</p>
<p><tt>remove</tt> también lista los paquetes SlackBuild que solo necesitaban los eliminados
(como hace la ventana) y el comando para eliminarlos; siguen instalados.</p>
<p>Antes de <tt>update</tt>, <tt>install</tt> y <tt>build</tt>, Silk comprueba el espacio libre
en disco como hace la ventana y pregunta si empezar cuando es poco; <tt>-y</tt> o
<tt>--force</tt> empiezan después del aviso, y sin un terminal para preguntar se
detiene.</p>
<p>Paquetes retenidos: <tt>update</tt> deja los paquetes retenidos en la lista propia de Silk
fuera de la actualización de sbopkg. slackpkg, slapt-get y slapt-src actualizan ahí todo lo
que ofrecen (Silk lo dice cuando hay paquetes retenidos); slackpkg, slapt-get y sbopkg siguen
sus propias listas, que <b>Retener seleccionados</b> también rellena.</p>
)"},
        {"Registro de actividad y problemas", R"(
<h2>Registro de actividad</h2>
<p>Silk registra lo que hace en <tt>~/.local/state/silk/silk.log</tt>: las versiones del
sistema y de las herramientas al arrancar, sus acciones y respuestas, cada comando, su salida
y su código de salida, y las comprobaciones posteriores. Solo usted puede leerlo. Cuando
supera los 4 MB se renombra a <tt>silk.log.1</tt> (hasta <tt>.5</tt>; el más antiguo se
descarta).</p>
<p><b>Si algo sale mal</b>, anote más o menos cuándo ocurrió: el registro muestra exactamente
qué se hizo y qué respondieron las herramientas. Inicie Silk con su usuario normal (no como
root), para que el registro sea el de su directorio personal.</p>
)"},
    };
    return topics;
}

} // namespace silk
