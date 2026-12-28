// The help text in Portuguese (Portugal): a translation of helptext.cpp, topic
// by topic. Keep it in step with the English text.
#include "helptext.h"

namespace silk {

const std::vector<HelpTopic>& helpTopicsPt() {
    static const std::vector<HelpTopic> topics = {
        {"Visão geral", R"(
<h2>Utilizar o Silk</h2>
<p>O Silk é uma interface para os gestores de pacotes do Slackware <b>slapt-get</b>,
<b>slapt-src</b>, <b>sbopkg</b> e <b>slackpkg</b>. Executa por si os que estão ativados,
mostra os resultados em listas e permite assinalar o que atualizar, instalar ou remover.</p>
<ul>
<li>Iniciado sem argumentos, o Silk abre esta janela. Com argumentos
(<tt>silk u</tt>, <tt>silk s name</tt> ...) funciona só no terminal; veja
<i>Modo de terminal</i>.</li>
<li>A janela corre com o seu utilizador. Da primeira vez que um gestor de pacotes tem de
ser executado, o Silk pede uma vez a palavra-passe de administrador e inicia um pequeno
auxiliar que corre como root e só aceita um conjunto fixo de ações.</li>
<li>Depois de cada instalação, atualização ou remoção, o Silk verifica ele próprio os
pacotes instalados e avisa se alguma coisa não foi concluída.</li>
<li>Tudo o que o Silk faz fica guardado no registo de atividade; veja
<i>Registo de atividade e problemas</i>.</li>
</ul>
<p>Escolha um tópico à esquerda.</p>
)"},
        {"Separador Slackware", R"(
<h2>Slackware</h2>
<p>Todos os pacotes da versão do Slackware: as séries principais, <i>extra</i>,
<i>pasture</i> e <i>testing</i>, com a versão mais recente de <i>patches</i>.</p>
<ul>
<li><b>Série</b>: mostrar só uma série.</li>
<li><b>Só pacotes não instalados</b> (assinalado por omissão): esconder o que está instalado
e atualizado. Desassinale para ver a versão completa.</li>
<li><b>Filtro</b>: mostrar só os nomes ou descrições que contêm o texto.</li>
<li>A coluna Estado diz <i>não instalado</i>, <i>instalado</i> ou <i>versão mais antiga
instalada</i>.</li>
<li><b>Instalar selecionados</b> usa o slackpkg ou o slapt-get, o que vier primeiro entre as
ferramentas ativadas; a nota acima da lista diz qual. Um pacote instalado na versão
listada é reinstalado (desassinale <b>Só pacotes não instalados</b> para o ver).</li>
<li><b>Reter selecionados</b> e <b>Retidos...</b>: impedir que pacotes sejam atualizados, como
no <i>Separador Atualizações</i>. Um pacote é retido na lista do Silk e tanto na
<tt>blacklist</tt> do slackpkg como no <tt>EXCLUDE=</tt> do slapt-get (os que estiverem ativados), seja qual for o que o instala.</li>
</ul>
<p>A lista vem das listas de pacotes que o slackpkg (ou o slapt-get) descarrega. Se o
separador disser que não a encontrou, procure atualizações uma vez com um deles ativado.</p>
)"},
        {"Separador Atualizações", R"(
<h2>Atualizações</h2>
<p>O Silk abre neste separador.</p>
<ul>
<li><b>Procurar atualizações</b> pergunta a cada gestor de pacotes ativado, pela ordem
definida nas Preferências, que pacotes instalados têm versões mais recentes.</li>
<li><b>Atualizar primeiro os dados dos repositórios</b>: descarregar as listas de pacotes
das ferramentas antes de procurar (recomendado; desassinale para procurar depressa com as
listas que já tem).</li>
<li>À direita da barra de estado: <b>Dados atualizados há 2 horas</b> (a atualização mais antiga das ferramentas ativadas),
ou <b>Estado dos mirrors: 1 aviso</b> a âmbar. Deixe o rato sobre o texto para ver o
mirror de cada ferramenta, quando os seus dados foram atualizados e a data da entrada mais
recente do seu ChangeLog, e os avisos: um mirror que uma atualização não conseguiu
contactar, dados não atualizados há 7 dias ou mais, ou um mirror do Slackware atrasado (a
entrada mais recente do seu ChangeLog é mais antiga do que a de outra fonte da mesma
versão, p. ex. a fonte OFFICIAL do slapt-get, embora tenha sido atualizado mais de um dia
depois). Clique para escrever o mesmo no registo. Os avisos também vão para o registo depois de cada procura.
O Silk não contacta nenhum servidor para isto: lê o que as ferramentas descarregaram. O
sbopkg mantém as datas dos ficheiros do servidor, por isso a hora da sua atualização só se
sabe depois de o Silk o ter atualizado.</li>
<li>Cada linha é uma atualização oferecida por uma ferramenta, com a cor da ferramenta. O
mesmo pacote pode aparecer duas vezes quando duas ferramentas o oferecem; atualize-o com
uma delas e a outra linha desaparece.</li>
<li>Assinale as que quer e carregue em <b>Atualizar selecionados</b>. O Silk pergunta
primeiro; veja <i>Instalar, atualizar, remover</i>.</li>
<li>Um pequeno triângulo amarelo com um ponto de exclamação entre a caixa e o nome:
o ChangeLog do pacote marca uma alteração
desde a versão instalada como correção de segurança (<tt>(* Security fix *)</tt>). A
contagem acima da lista diz quantas há. Clique com o botão direito na linha para ler as
alterações no separador <b>Changelog</b> (veja <i>Informação do pacote</i>).</li>
<li><b>Reter selecionados</b> retém os pacotes assinalados: o Silk junta-os à sua própria
lista (<tt>~/.config/silk-held</tt>) e deixa de os oferecer ou atualizar, seja qual for a
ferramenta, incluindo o slapt-src. Uma linha do slackpkg, do slapt-get ou do sbopkg também é
juntada à lista dessa ferramenta (a <tt>/etc/slackpkg/blacklist</tt> do slackpkg, o
<tt>EXCLUDE=</tt> do slapt-get no <tt>slapt-getrc</tt>, a <tt>/etc/sbopkg/blacklist</tt> do
sbopkg), para que a ferramenta também a deixe de fora no terminal. <b>Retidos...</b> lista
os pacotes retidos e onde cada um está retido; assinale os que quer libertar (de todas as
listas) e procure atualizações outra vez para os ver. Os padrões nas listas das
ferramentas (p. ex. <tt>kernel-.*</tt>) editam-se em <i>Ficheiro &gt; Configuração das
ferramentas</i>. Os dois botões também estão nos separadores <i>Slackware</i>, <i>Procurar
&amp; Instalar</i> e <i>Instalados</i>.</li>
</ul>
<p>Os ChangeLogs são os que as ferramentas descarregam quando atualizam: o do slackpkg (e
dos repositórios do slackpkg+), o do slapt-get e o do sbopkg. O slapt-src não guarda
nenhum, por isso as suas atualizações não têm changelog. O ChangeLog do SlackBuilds.org não
marca correções de segurança, por isso as atualizações do sbopkg nunca são marcadas.</p>
<p>A coluna <b>Série / Categoria</b> mostra a série do Slackware (a, ap, kde, ...) dos
pacotes do próprio Slackware e a categoria do SlackBuilds.org (audio, games, system, ...)
dos SlackBuilds: as linhas do sbopkg e do slapt-src, e os pacotes instalados compilados por
um script do SBo (etiqueta de compilação <tt>_SBo</tt>). As categorias vêm das cópias do
repositório do sbopkg e do slapt-src. Os outros pacotes não têm nenhuma. Os separadores
Procurar &amp; Instalar e Instalados têm a mesma coluna.</p>
<p>A coluna <b>Descrição</b> mostra a descrição curta do pacote, como nos separadores
Slackware e Procurar &amp; Instalar. Um pacote que é novo em vez de uma atualização (os
pacotes novos do slackpkg) tem a coluna <b>Instalado</b> vazia.</p>
)"},
        {"Separador Procurar & Instalar", R"(
<h2>Procurar &amp; Instalar</h2>
<ul>
<li>Escreva um nome (letras, algarismos e <tt>. _ + -</tt>) e carregue em <b>Enter</b> ou
<b>Procurar</b>. São pesquisados todos os gestores de pacotes ativados.</li>
<li>As linhas mostram a ferramenta, a versão oferecida, a versão instalada (se houver) e uma
descrição. Nos SlackBuilds a versão oferecida aparece completa, com arquitetura, compilação
e etiqueta (p. ex. <tt>1.5.5-x86_64-1_SBo</tt>), tal como a instalada, para que as duas se
possam comparar.</li>
<li>Assinale pacotes e carregue em <b>Instalar selecionados</b>. Os pacotes assinalados em
pesquisas anteriores ficam na lista, assinalados, para que uma só instalação junte várias
pesquisas. Um pacote já instalado é
atualizado quando é oferecida uma versão mais recente; um do slackpkg ou do slapt-get
instalado na mesma versão é reinstalado (<tt>slackpkg reinstall</tt>,
<tt>slapt-get --install --reinstall</tt>).</li>
<li><b>Reter selecionados</b> e <b>Retidos...</b>: impedir que pacotes sejam atualizados, como
no <i>Separador Atualizações</i>.</li>
</ul>
<p>Um pacote do SlackBuilds.org pode normalmente ser compilado com o slapt-src ou com o
sbopkg: a coluna Ferramenta diz qual linha é qual.</p>
)"},
        {"Separador Instalados", R"(
<h2>Instalados</h2>
<ul>
<li>Todos os pacotes instalados, com versão, origem (Slackware, SlackBuilds.org, ...),
série ou categoria (veja <i>Separador Atualizações</i>) e descrição. A descrição é a que o
próprio pacote traz, por isso os pacotes que compilou também têm a sua.</li>
<li><b>Série</b>: mostrar só uma série do Slackware. <b>Categoria</b>: mostrar só uma
categoria do SlackBuilds.org, ou <i>(outros)</i>: os pacotes que não têm série nem
categoria, como pacotes de terceiros e os que compilou. Escolher um valor num deles volta a
pôr o outro em <i>Todas</i>.</li>
<li><b>Filtro</b>: escreva parte de um nome, descrição, origem, série ou categoria
(p. ex. <tt>kde</tt>, <tt>games</tt>, <tt>editor</tt>).</li>
<li><b>Recarregar</b>: ler a lista outra vez (o Silk também o faz depois de cada
alteração).</li>
<li>Assinale pacotes e carregue em <b>Remover selecionados</b>. O Silk avisa quando outros
pacotes instalados precisam do que está a remover.</li>
<li><b>Reter selecionados</b> e <b>Retidos...</b>: impedir que pacotes sejam atualizados, como
no <i>Separador Atualizações</i>. Os pacotes instalados são retidos na lista do próprio
Silk, seja qual for a ferramenta que os instalou.</li>
</ul>
)"},
        {"Listas: rato e teclas", R"(
<h2>Trabalhar com as listas</h2>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><b>Clicar numa caixa</b></td><td>assinalar ou desassinalar o pacote</td></tr>
<tr><td><b>Duplo clique numa linha</b></td><td>assinalá-la ou desassinalá-la (nas listas da
janela principal; nas listas das janelas de informação do pacote e de Bibliotecas em falta
abre a informação do pacote)</td></tr>
<tr><td><b>Espaço</b> ou <b>Enter</b></td><td>assinalar as linhas selecionadas (selecione
várias com Shift + setas ou Shift + clique); se já estiverem todas assinaladas,
desassinalá-las</td></tr>
<tr><td><b>Shift + clique</b></td><td>assinalar (ou desassinalar) todas as linhas desde a
última em que clicou até esta</td></tr>
<tr><td><b>Clique direito num pacote</b>, ou a tecla <b>Menu</b> (Shift + F10)</td><td>abrir a
sua informação (veja <i>Informação do pacote</i>); funciona em todas as listas de
pacotes</td></tr>
<tr><td><b>Clicar no título de uma coluna</b></td><td>ordenar por essa coluna; clique outra vez
para inverter</td></tr>
<tr><td><b>Selecionar todos / Selecionar nenhum</b></td><td>assinalar todas as linhas que os filtros
mostram, ou desassinalar todas as linhas assinaladas</td></tr>
<tr><td><b>Ctrl + A</b></td><td>assinalar todas as linhas que os filtros mostram, como faz <b>Selecionar
todos</b>, e realçá-las (o Espaço depois desassinala-as todas)</td></tr>
<tr><td><b>Ctrl + Shift + A</b></td><td>desassinalar todas as linhas assinaladas, como faz
<b>Selecionar nenhum</b></td></tr>
<tr><td><b>Alt + 1</b> ... <b>Alt + 4</b></td><td>mostrar o separador Slackware, Atualizações,
Procurar &amp; Instalar ou Instalados</td></tr>
</table>
<p>Um pacote assinalado fica sempre na lista, seja qual for o filtro, a escolha de Série
ou Categoria ou a pesquisa: assinale pacotes, mude o filtro (ou procure outra vez),
assinale mais e trate de todos de uma vez. Um pacote que desassinale e que os filtros
esconderiam continua à vista até eles mudarem.</p>
<p>As cores das linhas indicam que gestor de pacotes as ofereceu; definem-se nas
Preferências.</p>
)"},
        {"Instalar, atualizar, remover", R"(
<h2>Antes e depois de uma alteração</h2>
<p>Carregar em <b>Instalar</b>, <b>Atualizar</b> ou <b>Remover selecionados</b> abre uma
confirmação com a lista dos pacotes. Nada acontece até responder <b>Sim</b>.
Clique com o botão direito num pacote da lista (ou carregue na tecla Menu) para ver a sua
informação; essa janela fica por cima até a fechar.</p>
<p>Antes disso, o Silk verifica o espaço livre em disco onde as ferramentas vão escrever:
as suas pastas de transferências, as pastas de compilação dos SlackBuilds (o <tt>TMP</tt>
do sbopkg, p. ex. <tt>/tmp/SBo</tt>, e o <tt>BUILDDIR</tt> do slapt-src), as fontes e os
pacotes compilados do sbopkg, e <tt>/</tt>, onde os pacotes são instalados. Quando um
sistema de ficheiros tem menos de 5 GB livres e nele se compilam SlackBuilds, ou menos de
1 GB nos outros casos, o Silk diz qual e pergunta: <b>Cancelar</b> (liberte algum espaço,
p. ex. com <i>Ficheiro &gt; Limpar caches</i>) ou <b>Começar mesmo assim</b> (não há
problema quando os pacotes são pequenos).</p>
<ul>
<li><i>Pacotes em itálico</i> são acrescentados pelas ferramentas: dependências que também
vão ser instaladas ou compiladas, ou outros pacotes que o slapt-get atualiza pelo caminho.
O Silk descobre-os perguntando primeiro às ferramentas (slapt-get e slapt-src) ou lendo ele
próprio os requisitos dos SlackBuilds (sbopkg, que não trata de dependências).</li>
<li>Avisos a laranja: pacotes que o slapt-get iria <b>remover</b> por causa de conflitos,
problemas comunicados pelas ferramentas e, ao remover, pacotes instalados que precisam do
que remove: os que o declaram (SlackBuilds, pacotes do slapt-get) e aqueles cujos programas
ou bibliotecas usam as suas bibliotecas partilhadas, o que também abrange os pacotes do
próprio Slackware. Uma biblioteca que outro pacote instalado também fornece não conta.</li>
<li>As dependências de SlackBuilds em falta (sbopkg, slapt-src) têm uma caixa e estão
assinaladas: desassinale uma para a <b>ignorar</b>, p. ex. quando outro pacote já fornece o
que ela dá (<tt>nodejs24-bin</tt> em vez de <tt>nodejs22</tt>). O Silk mostra a laranja o
que não vai ser compilado; a compilação pode falhar sem isso. Ao slapt-src é então dito que
não procure dependências (<tt>-n</tt>), e o Silk dá-lhe as que continuam assinaladas.</li>
<li>Os SlackBuilds (sbopkg, slapt-src) são listados e compilados por <b>ordem de
dependências</b>: cada um depois dos pacotes de que precisa entre os que vão ser
compilados, também através de outros (se A precisa de B e B precisa de C e D, selecionar
A, B, C e D compila C, D, B, A). Os pacotes que não dependem uns dos outros mantêm a ordem
da lista.</li>
<li>Ao remover, os pacotes SlackBuild de que <b>só o que remove precisa</b> são listados em
itálico, <b>desassinalados</b>, p. ex. <i>gtest (já não necessário, necessário a: 2geom)</i>:
assinale um para o remover também. O Silk segue os requisitos dos SlackBuilds
(<tt>REQUIRES</tt>) do que remove, diretamente e através de outros, e oferece os pacotes
<tt>_SBo</tt> instalados de que nada mais instalado precisa e cujas bibliotecas partilhadas
nenhum outro programa instalado usa. Os pacotes do próprio Slackware nunca são oferecidos.
Se assinalar um de que outro pacote listado precisa e esse fica, o Silk mantém-no e
di-lo a laranja. Limites: o Slackware não regista porque é que um pacote foi instalado, por
isso pode ser oferecida uma dependência que também usa diretamente, ou que só é precisa
para compilar (volta a ser precisa na próxima atualização); os módulos Python ou Perl que um
script importa não se veem; as dependências opcionais (<tt>%README%</tt>) nunca são
seguidas. É por isso que começam desassinalados.</li>
<li><b>Árvore de dependências...</b> (para SlackBuilds) mostra todas as dependências de baixo
para cima: cada pacote depois daqueles de que precisa, que é a ordem de compilação. As que
faltam estão assinaladas: desassinale uma para a ignorar. Assinale instaladas para as
<b>recompilar</b> também. Clique com o botão direito num pacote (ou carregue na tecla Menu)
para ver a sua informação, como na confirmação.</li>
</ul>
<h2>Outra ferramenta de pacotes a trabalhar</h2>
<p>Antes de uma procura de atualizações, uma instalação, uma atualização ou uma remoção, o
Silk procura uma ferramenta de pacotes já em execução fora do Silk (slackpkg, sbopkg,
slapt-get, slapt-src, installpkg, upgradepkg, removepkg, pkgtool) e um ficheiro de bloqueio
que o slackpkg tenha deixado em <tt>/var/lock</tt>. Duas ferramentas a alterar pacotes ao
mesmo tempo podem deixar a base de dados de pacotes inconsistente, por isso o Silk
lista-as e pergunta: <b>Cancelar</b> (a predefinição) ou <b>Executar mesmo assim</b>. As
pesquisas e os comandos só de leitura das ferramentas não contam. Uma procura em segundo
plano espera e tenta outra vez uma hora depois. O slackpkg não corre enquanto o seu ficheiro
de bloqueio existir; se nenhum slackpkg estiver a correr, apague o ficheiro como root.</p>
<p>Enquanto um gestor de pacotes corre, o registo em baixo mostra o que ele escreve e
<b>Cancelar</b> para-o (o Silk avisa que interromper uma instalação pode deixar um pacote
meio instalado).</p>
<p>Quando o próprio slackpkg está entre as atualizações, o Silk atualiza-o primeiro,
sozinho, e atualiza os dados de pacotes dele antes dos outros: um slackpkg novo pode
guardar os dados de outra forma. Se trouxer um slackpkg.conf (ou slackpkgplus.conf) novo,
os outros pacotes dele esperam: junte o ficheiro .new e depois procure atualizações outra
vez.</p>
<p>No fim o Silk verifica os pacotes instalados: o registo diz <i>Verificado: as ...
operações foram concluídas</i>, ou uma mensagem lista o que não foi concluído. Se um kernel
foi atualizado ou foram instalados novos ficheiros de configuração (.new), o Silk avisa.</p>
)"},
        {"Informação do pacote", R"(
<h2>Informação do pacote</h2>
<p>Clique com o <b>botão direito</b> num pacote instalado em qualquer lista, ou selecione-o
e carregue na tecla <b>Menu</b> (Shift + F10). Cada pacote abre numa janela própria, que não
bloqueia a janela principal. Mostra a versão, arquitetura, compilação e origem do pacote, a
data de instalação, o tamanho, a série ou categoria e de onde foi instalado, e estes
separadores:</p>
<ul>
<li><b>Descrição</b>: as ligações podem ser clicadas.</li>
<li><b>Ficheiros</b>: todos os ficheiros do pacote; escreva no filtro para encontrar um.</li>
<li><b>Script de instalação</b>: o doinst.sh do pacote, quando tem um.</li>
<li><b>Histórico</b>: versões anteriores, quando cada uma foi instalada e quando foi
atualizada ou removida.</li>
<li><b>Changelog</b>: as entradas do ChangeLog mais recentes do que a versão instalada, das
mais recentes para as mais antigas, com as correções de segurança marcadas; as ligações
podem ser clicadas. Aparece para uma atualização e para qualquer pacote com entradas mais
recentes no seu ChangeLog (o do Slackware, o do slackpkg+ ou o do SlackBuilds.org, pela
etiqueta de compilação).</li>
<li><b>Necessário a</b>: os pacotes que dependem deste. Duas fontes: o que os SlackBuilds e
os pacotes de terceiros declaram (diretamente ou através de outros) e, marcados
<i>biblioteca partilhada</i>, os pacotes instalados cujos programas ou bibliotecas usam as
bibliotecas partilhadas deste pacote. Os pacotes do próprio Slackware não declaram
dependências, por isso para eles é o segundo tipo que conta. Por omissão só os pacotes
instalados (são esses os afetados se o remover); desassinale <i>Só pacotes instalados</i>
para ver todos os declarados nos repositórios.</li>
<li><b>Precisa de</b>: o contrário, o que este pacote precisa, em duas partes.
<i>Dependências declaradas</i>: o que o seu SlackBuild (REQUIRES) ou pacote do slapt-get
declara, diretamente ou através de outros; as não instaladas aparecem a cinzento (as
alternativas do slapt-get, <i>a | b</i>, são todas listadas, por isso uma delas pode
estar). <i>Bibliotecas partilhadas</i>: os pacotes instalados que fornecem as bibliotecas
que os seus programas e bibliotecas usam e, primeiro e a laranja, qualquer biblioteca que
nada fornece, com o que a resolveria.</li>
</ul>
<p>Em <b>Necessário a</b> e <b>Precisa de</b>, clique com o botão direito num pacote
instalado (ou faça duplo clique, ou selecione-o e carregue em Enter) para abrir a sua
informação numa janela nova, no mesmo separador, um pouco abaixo e à direita. Podem estar
abertas várias janelas ao mesmo tempo e a janela principal continua a poder ser usada; um
pacote já aberto é trazido para a frente. <b>Fechar</b> ou Escape fecha uma janela. Uma
janela mostra os pacotes como estavam quando foi aberta. Clique no título de uma coluna para
ordenar por ela; clique outra vez para inverter a ordem.</p>
)"},
        {"Registo e progresso", R"(
<h2>O registo em baixo</h2>
<ul>
<li>Mostra cada comando (na cor da ferramenta) e o que ele escreve, as notas do Silk a
cinzento, os avisos a laranja e os erros a vermelho.</li>
<li>O texto junto à barra de progresso mostra o que está a correr, incluindo o progresso
das transferências e das compilações.</li>
<li><b>Cancelar</b> para o gestor de pacotes em execução; <b>Limpar registo</b> esvazia o
painel (o registo de atividade guarda tudo).</li>
<li><b>Ctrl + roda do rato</b> sobre o registo muda o tamanho da letra (também nas
Preferências).</li>
<li>Arraste a barra entre as listas e o registo para dar mais espaço a um deles.</li>
</ul>
)"},
        {"Ficheiro > Preferências", R"(
<h2>Preferências (F2)</h2>
<ul>
<li><b>Gestores de pacotes</b>: assinale os que quer usar; selecione um e use os botões
<b>Cima</b> e <b>Baixo</b> para definir a ordem por que são executados. As ferramentas não instaladas são marcadas; a barra de
estado marca as ferramentas ativadas que faltam.</li>
<li><b>Cores</b>: a cor de cada ferramenta nas listas e no registo;
<b>Cores predefinidas</b> repõe-nas.</li>
<li><b>Registo</b>: o tamanho da letra do registo (6 a 24 pontos).</li>
<li><b>Modo escuro</b>: texto claro sobre fundo escuro, usando a variante escura do tema GTK
(quando o tema tem uma) e do tema de ícones, para que os ícones continuem visíveis. As cores
predefinidas das ferramentas mudam com ele; as cores que escolheu ficam.</li>
<li><b>Idioma</b>: o idioma da janela, das suas mensagens e da área de notificação:
<b>Predefinição do sistema</b> segue o idioma do ambiente de trabalho (inglês quando o Silk
não tem tradução para ele), ou escolha Deutsch, English, Español, Français, Italiano ou
Português. Aplica-se quando o Silk volta a ser iniciado. Estas páginas de ajuda também o
seguem; o modo de terminal segue o
<tt>LANG</tt>.</li>
<li><b>Área de notificação e início de sessão</b>: o ícone na área de notificação, as
procuras automáticas de atualizações e iniciar o Silk no início de sessão (veja <i>Área de
notificação</i>).</li>
<li><b>Compilação</b>: <b>Tarefas de compilação em paralelo</b> define <tt>MAKEFLAGS=-jN</tt>
para os SlackBuilds que o sbopkg e o slapt-src compilam (até 256; o diálogo diz quantos
processadores o computador tem), aqui e no modo de terminal. Desassinalado, o Silk não mexe
no MAKEFLAGS. Um MAKEFLAGS definido no ficheiro de configuração de uma ferramenta prevalece
sempre: o sbopkg lê o <tt>/etc/sbopkg/sbopkg.conf</tt> depois do ambiente.</li>
</ul>
<p>As ferramentas ativadas são numeradas por esta ordem; as opções <tt>-1</tt> ...
<tt>-4</tt> do modo de terminal usam estes números. As definições são guardadas em
<tt>~/.config/silk.conf</tt>.</p>
)"},
        {"Ficheiro > Configuração das ferramentas", R"(
<h2>Configuração das ferramentas (F3)</h2>
<p>Edite os ficheiros de configuração dos gestores de pacotes em /etc: slackpkg.conf, mirrors
e a sua blacklist e, quando o slackpkg+ está instalado, slackpkgplus.conf (os seus
repositórios extra e as suas prioridades); sbopkg.conf e a sua blacklist; slapt-getrc;
slapt-srcrc. Só são listados os ficheiros das ferramentas ativadas nas Preferências, pela
ordem das ferramentas aí definida.</p>
<ul>
<li>Escolha um ficheiro à esquerda (cada um na cor da sua ferramenta, como definida nas Preferências) e edite-o
à direita.</li>
<li><b>Guardar...</b> mostra as suas alterações (linhas removidas a vermelho, acrescentadas
a verde) e qualquer problema encontrado: nenhum ou vários mirrors do slackpkg ativados, uma
linha SOURCE em falta, um erro de sintaxe da shell. Nada é escrito até responder Sim.</li>
<li>A versão anterior é guardada como <tt>&lt;file&gt;.silk.bak</tt>; o ficheiro fica
pertencente ao root e sem permissão de escrita para outros utilizadores.</li>
<li><b>Repor</b> descarta as suas alterações. <b>Corrigir proprietário</b> fica ativo quando
um ficheiro não pertence ao root ou pode ser escrito por outros, e corrige isso sem alterar
o conteúdo.</li>
</ul>
)"},
        {"Ficheiro > Instalar gestores de pacotes", R"(
<h2>Instalar gestores de pacotes (F4)</h2>
<p>Instala os gestores de pacotes com que o Silk trabalha que ainda não estão no sistema.</p>
<ul>
<li><b>slackpkg</b>: o pacote do próprio Slackware, para o Slackware 15.0 ou -current, é
descarregado de mirrors.slackware.com e só é instalado se corresponder à soma de controlo
incluída no Silk. Depois ative um mirror em /etc/slackpkg/mirrors (Ficheiro &gt;
Configuração das ferramentas) e execute <tt>slackpkg update gpg</tt> como root uma vez.</li>
<li><b>sbopkg</b>: o seu pacote de lançamento é descarregado de github.com/sbopkg e só é
instalado se corresponder à soma de controlo incluída no Silk.</li>
<li><b>slapt-get</b> e <b>slapt-src</b>: compilados e instalados com o sbopkg a partir dos
seus SlackBuilds do SlackBuilds.org. O slapt-src precisa do slapt-get e ambos precisam do
sbopkg, por isso escolher um assinala aquilo de que precisa.</li>
<li>O Silk lista os passos e pergunta antes de começar. Cada passo tem de funcionar antes de
o seguinte correr. Um gestor instalado é ativado nas Preferências.</li>
<li>Um slapt-get novo precisa de uma fonte de pacotes: verifique o SOURCE= no slapt-getrc
(Ficheiro &gt; Configuração das ferramentas).</li>
</ul>
<p>Da primeira vez que o Silk arranca, oferece-se para instalar o slackpkg e o sbopkg quando
faltam.</p>
)"},
        {"Ficheiro > Limpar caches", R"(
<h2>Limpar caches (F5)</h2>
<p>Os pacotes e fontes descarregados, e as pastas de compilação, só voltam a ser precisos
para reinstalar ou recompilar. A lista mostra cada um com a sua localização e tamanho; os das
ferramentas ativadas que contêm alguma coisa estão assinalados.</p>
<ul>
<li><b>Limpar selecionados</b> pergunta primeiro, limpa e diz quanto espaço foi libertado.</li>
<li><b>Atualizar tamanhos</b> mede outra vez.</li>
</ul>
<p>O slapt-get e o slapt-src usam o seu próprio comando de limpeza (mantendo as suas listas
de pacotes). Nos pacotes compilados do sbopkg em /tmp, só são apagados os pacotes
<tt>*_SBo</tt>, nunca mais nada em /tmp.</p>
)"},
        {"Ficheiro > Ficheiros de configuração (.new)", R"(
<h2>Ficheiros de configuração (.new) (F6)</h2>
<p>Quando um pacote traz uma nova versão de um ficheiro de configuração que alterou, o seu
ficheiro é mantido e o novo é instalado ao lado como <tt>&lt;file&gt;.new</tt>. Depois de
uma instalação destas o Silk oferece-se para os rever; esta janela lista-os a qualquer
momento.</p>
<ul>
<li><b>Mostrar diferenças</b> (ou duplo clique): as suas linhas a vermelho, as novas a
verde.</li>
<li><b>Juntar...</b>: para cada alteração escolha <i>Manter as minhas</i>, <i>Aceitar a
nova</i> ou <i>Manter ambas</i>; o separador <b>Resultado</b> mostra o ficheiro junto e ainda
pode ser editado. Guardar mantém o seu ficheiro como <tt>&lt;file&gt;.orig</tt> e apaga o
ficheiro .new. Os ficheiros que só o root pode ler são lidos com privilégios de
administrador, depois de perguntar.</li>
<li><b>Usar ficheiro novo</b>: a versão nova substitui a sua (guardada como
<tt>&lt;file&gt;.orig</tt>).</li>
<li><b>Apagar ficheiro novo</b>: manter o seu e descartar o novo.</li>
</ul>
<p>Os ficheiros em que não mexer ficam pendentes. Como no slackpkg, os ficheiros de contas
(passwd, shadow, group, gshadow) e a configuração de rede nunca são oferecidos.</p>
<p>Antes de usar ou apagar a versão nova das definições de um gestor de pacotes
(slackpkg.conf, mirrors, slackpkgplus.conf, as blacklists, sbopkg.conf, slapt-getrc,
slapt-srcrc), o Silk avisa: um ficheiro mirrors novo normalmente não tem nenhum espelho
ativo, e o slackpkg 16 não corre com um slackpkg.conf desatualizado. <b>Juntar...</b>
mantém as suas definições.</p>
)"},
        {"Ficheiro > Bibliotecas em falta", R"(
<h2>Bibliotecas em falta (F7)</h2>
<p>Lista os programas e bibliotecas instalados que precisam de uma biblioteca partilhada que
nada no sistema fornece, e que por isso não arrancam ou não carregam. Isto acontece quando
uma biblioteca é atualizada para uma versão nova (os programas compilados com a antiga têm
de ser recompilados) ou quando um pacote é removido. Os pacotes do próprio Slackware não
registam as suas dependências; esta verificação encontra as que faltam a partir dos
próprios programas.</p>
<p><b>O que fazer</b> diz como resolver cada uma:</p>
<ul>
<li><b>instalar</b> um pacote: um pacote do Slackware não instalado tem a biblioteca (pelas
listas de ficheiros do slackpkg, descarregadas por <tt>slackpkg update</tt>);</li>
<li><b>atualizar ou reinstalar</b> um pacote: está instalado, mas numa versão sem a
biblioteca;</li>
<li><b>recompilar</b> o pacote: está instalada uma versão mais recente da biblioteca;
recompile-o, p. ex. a partir do separador Procurar ou da árvore de dependências;</li>
<li><b>não está no Slackware</b>: pode vir de um SlackBuild.</li>
</ul>
<p>Os plugins e módulos (ficheiros fora das pastas de programas e bibliotecas) só falham
quando são usados, e os programas empacotados em <tt>/opt</tt> têm muitas vezes alguns para
funções opcionais; ficam escondidos a não ser que <b>Mostrar plugins e módulos</b> esteja
assinalado. Clique no título de uma coluna para ordenar por ela; clique outra vez para
inverter a ordem. Clique com o botão direito num pacote (ou faça duplo clique, ou
selecione-o e carregue em Enter) para abrir a sua informação. A janela não bloqueia a janela
principal.</p>
<p>Depois de cada instalação, atualização ou remoção o Silk faz esta verificação sozinho e
avisa no registo sobre programas e bibliotecas que precisam de uma biblioteca em falta. A
mesma análise diz que pacotes instalados usam as bibliotecas de cada pacote e de que pacotes
vêm as bibliotecas de cada um: os separadores <b>Necessário a</b> e <b>Precisa de</b> da informação do pacote e o aviso antes de uma remoção vêm dela. No terminal,
<tt>silk libs</tt> faz esta verificação e <tt>silk r</tt> avisa e pergunta antes de remover
um pacote cujas bibliotecas estão em uso. Só as bibliotecas partilhadas
são verificadas: os programas que os scripts chamam, os módulos Perl ou Python e os
ficheiros de dados não.</p>
)"},
        {"Menu Ajuda", R"(
<h2>Ajuda</h2>
<ul>
<li><b>Utilizar o Silk</b> (F1): esta ajuda.</li>
<li><b>Acerca do Silk</b>: versão, os gestores de pacotes encontrados e as versões com que o
Silk foi testado, créditos e licença.</li>
</ul>
<p>Se um gestor de pacotes tem uma versão diferente daquela com que o Silk foi testado, o
registo di-lo quando o Silk arranca: o que ele escreve pode ter mudado.</p>
)"},
        {"Área de notificação", R"(
<h2>Área de notificação</h2>
<p>Com <b>Mostrar um ícone na área de notificação</b> (Preferências), o Silk mantém um ícone
na área de notificação do ambiente de trabalho (KDE Plasma, XFCE): o logótipo enquanto não
há atualizações, o logótipo com um smoking vermelho quando a lista de Atualizações tem
atualizações.</p>
<ul>
<li>O seu menu diz quantas atualizações há e quantas são correções de segurança (ou que uma
procura está a correr ou falhou),
e tem <b>Abrir o Silk</b>, <b>Procurar atualizações</b> (em segundo plano: a janela não
abre) e <b>Sair</b>.</li>
<li>Fechar a janela principal só a esconde; o Silk continua na área de notificação.
<b>Sair</b> no menu da área de notificação, ou Ficheiro &gt; Sair (Ctrl+Q), termina-o.</li>
<li><b>Procurar atualizações automaticamente, a cada N horas</b> (1 a 40): o Silk atualiza os
dados dos repositórios e lista as atualizações de todas as ferramentas ativadas, como faz
<b>Procurar atualizações</b>, sem abrir a janela. Conta a partir da última procura, também
depois de reiniciar, e espera dois minutos depois de o Silk arrancar. Salta uma vez enquanto
o Silk está ocupado ou enquanto tem linhas assinaladas na lista de Atualizações.</li>
<li>As procuras em segundo plano não precisam de palavra-passe: o polkit deixa o utilizador
sentado ao computador iniciar um auxiliar reduzido que só pode atualizar as listas de
pacotes e listar atualizações, nunca instalar, remover ou alterar ficheiros. Isto exige o
Silk instalado em /usr com a sua política polkit; caso contrário o registo diz porque é que
a procura não pode correr. Instalar ou atualizar continua a pedir a palavra-passe.</li>
<li><b>Iniciar o Silk no início de sessão</b> junta o Silk ao arranque automático do
ambiente de trabalho (<tt>~/.config/autostart/silk.desktop</tt>). Com o ícone na área de
notificação, o Silk arranca na área de notificação; sem ele, abre a janela principal.</li>
<li>Onde o ambiente de trabalho não tem área de notificação, a opção aparece desativada.</li>
<li>Só corre um Silk de cada vez: iniciar o Silk outra vez (pelo menu, por exemplo) mostra a
janela do Silk que já corre, esteja na área de notificação, minimizada ou atrás de outras
janelas, e o novo sai. Iniciado no início de sessão enquanto outro Silk corre, sai sem dizer
nada.</li>
</ul>
)"},
        {"Modo de terminal", R"(
<h2>Modo de terminal</h2>
<p>Com argumentos, o Silk funciona só no terminal:
<tt>silk command [options] [programs]</tt>. As ferramentas correm no terminal (através do
sudo quando não é root), por isso as suas próprias perguntas podem ser respondidas como
habitualmente.</p>
<table border="1" cellpadding="4" cellspacing="0">
<tr><td><tt>u</tt>, <tt>update</tt></td><td>atualizar as listas de pacotes e atualizar o sistema</td></tr>
<tr><td><tt>s</tt>, <tt>search</tt></td><td>procurar pacotes e SlackBuilds</td></tr>
<tr><td><tt>b</tt>, <tt>build</tt></td><td>descarregar pacotes / compilar SlackBuilds</td></tr>
<tr><td><tt>i</tt>, <tt>install</tt></td><td>instalar pacotes / compilar e instalar SlackBuilds</td></tr>
<tr><td><tt>c</tt>, <tt>clean</tt></td><td>limpar caches (mostra o seu tamanho e pergunta)</td></tr>
<tr><td><tt>r</tt>, <tt>remove</tt></td><td>remover pacotes com o removepkg, uma vez; com
<tt>-[1-4]</tt>, através dessas ferramentas</td></tr>
<tr><td><tt>l</tt>, <tt>list</tt></td><td>listar pacotes</td></tr>
<tr><td><tt>info</tt></td><td>detalhes de pacotes instalados (não precisa de root)</td></tr>
<tr><td><tt>libs</tt></td><td>programas e bibliotecas que precisam de uma biblioteca partilhada em falta, e
o que resolveria (não precisa de root; <tt>-p</tt> também os plugins)</td></tr>
<tr><td><tt>changelog</tt></td><td>as entradas do ChangeLog mais recentes do que a versão instalada,
marcando as correções de segurança (não precisa de root; da última atualização das ferramentas)</td></tr>
</table>
<p>Opções: <tt>-y</tt> não perguntar; <tt>--force</tt> correr mesmo com outra ferramenta de
pacotes a trabalhar (senão o Silk lista-a e para); <tt>-1</tt> ... <tt>-4</tt> que ferramentas correr e por
que ordem (p. ex. <tt>silk u -31</tt>); <tt>-f</tt> ou <tt>--files</tt> com info, listar também
os ficheiros; <tt>-p</tt> ou <tt>--plugins</tt> com libs, também plugins e módulos;
<tt>-h</tt> ou <tt>--help</tt> mostra tudo isto e a numeração atual das ferramentas;
<tt>--version</tt> mostra a versão.</p>
<p><tt>remove</tt> também lista os pacotes SlackBuild de que só os removidos precisavam (como
faz a janela) e o comando para os remover; continuam instalados.</p>
<p>Antes de <tt>update</tt>, <tt>install</tt> e <tt>build</tt>, o Silk verifica o espaço livre
em disco como faz a janela e pergunta se deve começar quando é pouco; <tt>-y</tt> ou
<tt>--force</tt> começam depois do aviso, e sem um terminal para perguntar para.</p>
<p>Pacotes retidos: <tt>update</tt> deixa os pacotes retidos na lista do próprio Silk fora da
atualização do sbopkg. O slackpkg, o slapt-get e o slapt-src atualizam tudo o que oferecem
nesse caso (o Silk avisa quando há pacotes retidos); o slackpkg, o slapt-get e o sbopkg
seguem as suas próprias listas, que <b>Reter selecionados</b> também preenche.</p>
)"},
        {"Registo de atividade e problemas", R"(
<h2>Registo de atividade</h2>
<p>O Silk regista o que faz em <tt>~/.local/state/silk/silk.log</tt>: as versões do sistema e
das ferramentas quando arranca, as suas ações e respostas, cada comando, o que ele escreve e
o código de saída, e as verificações no fim. Só o utilizador o pode ler. Quando passa dos 4 MB
é renomeado para <tt>silk.log.1</tt> (até <tt>.5</tt>; o mais antigo é apagado).</p>
<p><b>Se alguma coisa correr mal</b>, anote mais ou menos quando aconteceu: o registo mostra
exatamente o que foi feito e o que as ferramentas responderam. Inicie o Silk com o seu
utilizador normal (não como root), para que o registo seja o da sua pasta pessoal.</p>
)"},
    };
    return topics;
}

} // namespace silk
