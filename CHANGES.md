# O que mudou (em relacao ao seu LainWM-1.0 Alpha Modern)

## Gambiarras corrigidas
- **Basemenu.cc**: voltou ao desenho normal do menu (fundo/titulo/destaque vem do style, como no Blackbox).
  Removidos: variaveis globais soltas (`x`, `gc`, `report`, `values`, ...), todos os `x=0;` que
  anulavam codigo, o bloco "TESTING" do Xft (vazava um XftDraw a cada item e usava tela 0 fixa)
  e um `XNextEvent` perdido dentro do calculo da largura do titulo (travava/engolia eventos).
- **Screen.cc**: a janela de geometria (mostrada ao mover/redimensionar) estava quebrada
  (`geom_window` nunca recebia valor; XCreateWindow orfao + pixmap vazado). Reescrita.
- **BaseDisplay.cc**: escolhia o visual TrueColor "mais fundo", ou seja o de 32 bits (ARGB). Em X moderno
  isso deixava barra/menus pretos e dava BadMatch. Agora usa o visual padrao da tela.
- **Toolbar.cc**: codigo morto do Xft removido.
- `basename`/`strcasestr` locais renomeados e sem guards confusos; config.h escrito a mao.

## Mais leve
- Xft/fontconfig/freetype removidos: so liga com libX11 e libXext.
- Binario: 174 KB (-Os, gc-sections, strip). ~5,8 MB de RAM (RSS) no teste com Xvfb.
- Sem exceptions/RTTI. Makefile com dependencias automaticas (-MMD).
- Removidos: bsd-snprintf, autotools quebrado, Makefiles .am/.in.

## Opcionais
- Xinerama/Xrandr detectados por pkg-config (-DHAVE_XINERAMA / -DHAVE_XRANDR).

## O que se perdeu
- O "tint" azul/verde translucido dos menus (Xft). Nunca funcionou como transparencia real sem compositor.
  Para a cor, edite `menu.frame.color/colorTo` no style `data/styles/LainOS`.

## Nao testado
- Compilar COM Xinerama/Xrandr (sem os -dev neste ambiente; so o caminho sem eles foi testado).
- Fontes: o Xvfb de teste nao tem fontes X, entao textos da barra/titulo nao foram verificados.
- Hardware real, multi-monitor, arrastar janelas com mouse.

## EWMH completado (rodada 2)
- `make debug` corrigido (o strip era fixo; agora usa `$(STRIP)`). Gera binario com simbolos de debug.
- `_NET_WM_STATE`: publica MAXIMIZED_VERT/HORZ, SHADED, STICKY, HIDDEN e FOCUSED, e aceita mensagens
  add/remove/toggle de apps e pagers. (FULLSCREEN, ABOVE e BELOW ainda nao existem.)
- `_NET_ACTIVE_WINDOW`: alem de publicar a janela ativa, agora aceita pedido de ativacao
  (restaura se minimizada, troca de desktop, levanta e foca).
- `_NET_WM_DESKTOP`: atualizado sempre que a janela muda de desktop (-1/0xFFFFFFFF quando sticky) e aceita
  pedido para mover a janela; `_NET_CURRENT_DESKTOP` agora acompanha troca feita pela barra/menu.
- Testado no Xvfb com um cliente que manda as mensagens e le as propriedades (todos os casos acima passaram).

## lainshell (rodada 3): o desktop do design, em codigo
`shell/lainshell.c` (so Xlib, ~28 KB, ~3 MB de RAM): barra superior com 5 atalhos centralizados e relogio;
passar o mouse mostra um "x" que remove o atalho/relogio; botao de energia no canto inferior esquerdo
(Desligar / Reiniciar); janela Navi (o LainWM da moldura e o botao de fechar); terminal (xterm com as
cores do tema); tela branca "Estamos sempre conectados." ao ligar.
- `make` gera `lainwm` e `lainshell`; `make install` instala tambem `lainwm-session`, `lainwmrc` padrao e
  `share/xsessions/lainwm.desktop`.
- Atalhos: `~/.lainshellrc` (5 linhas, um comando por linha). Energia: `LAINSHELL_POWEROFF` / `LAINSHELL_REBOOT`
  (padrao `poweroff` / `reboot`); `LAINSHELL_DRY=1` so imprime.
- Testado no Xvfb: tela branca, hover e remocao de icone, menu de energia, clique em Reiniciar (modo DRY), sessao completa.
- NAO testado: desligar/reiniciar de verdade, xterm (nao tinha no teste), uso com sistema real.
- Fica de fora do design: o cartao de paleta e o fade da tela branca (precisaria de compositor).

## Rodada 4: instalacao, caminhos portateis, warnings
- **Makefile**: `install` agora depende de `all` (antes podia faltar o `lainshell`). Sugestao sua, aproveitada.
- **Caminho portatil** (`src/Paths.cc`): menu e styles sao achados a partir de onde o executavel esta, nao de um
  caminho fixo; `@DATADIR@` e `~/` funcionam dentro do menu. `lainwm -version` mostra a pasta escolhida.
- `lainwm-session` tambem sem caminho fixo.
- **lainshell**: linhas de `~/.lainshellrc` maiores que 255 caracteres eram cortadas e o resto virava outro atalho; agora a linha longa e ignorada com aviso.
- **Warnings perigosos**: estouro de buffer em `[style]`, `[include]` e `[stylesdir]` do menu (caminho longo);
  queda do WM se `HOME` nao existisse; `sprintf` -> `snprintf` em buffers de DISPLAY e do rc; 27 `fprintf(msg)` onde a
  mensagem poderia virar formato -> `fputs`; atribuicao encadeada indefinida em `Basemenu.cc`.
- Sobram so avisos inofensivos (`else` ambiguo ja com a indentacao correta, 1 variavel nao usada).
- README reescrito.

## Redesign LainRS / LainWM (2026-12-05)
- Separada a sequência de boot em `shell/boot_sequence.c` e `.h`, mantendo a lógica de janela do gerenciador inalterada; o `src/Paths.cc` foi adaptado apenas para descoberta portátil de recursos e tema padrão.
- Incluídos novo tema claro de contornos retos, fundo pontilhado, barra/menu reorganizados, janela Navi e arte de boot preservada em proporção.
- Tornados consistentes o menu padrão e o template `data/menu.in`; o script `lainwm-session` é executável também no checkout e a instalação por `DESTDIR` foi validada.
- Validados `make`, `make install DESTDIR=...`, sessão instalada no Xvfb em 1024×768 e a opção `lainshell --no-welcome`. O tema e os caminhos instalados foram conferidos com `lainwm -version`.
- As partes novas e `Paths.cc` compilam sem avisos. Permanecem avisos de C++ herdados em `Image.cc`, `LinkedList.cc`, `Screen.cc`, `Toolbar.cc`, `Window.cc` e `lainwm.cc`.

## Redesign LainRS / LainWM — interface detalhada (2026-12-05)
- A sequência de inicialização foi ampliada para aproximadamente 14,5 segundos e dividida em cinco estados com cartões informativos, indicador de progresso e HUD.
- O desktop ganhou mapa Wired com nós identificados, log de sessão, monitores de memória e rede e painel Navi reposicionado, além da barra de status LainRS.
- O terminal deixou de abrir automaticamente; `lainshell --terminal` permite solicitá-lo explicitamente.
- Recompilação e `make install DESTDIR=...` verificados; a sessão completa foi executada em Xvfb 1024×768 sem erro do LainWM.
- Gravado novo vídeo silencioso em H.264, 1024×768 a 20 fps, com 19 segundos para mostrar as etapas de boot e a sessão pronta.
- A interface foi revisada em quadros representativos; a redistribuição inclui fontes e assets, sem objetos do build.

## Navegação Wired / LainWM (2026-12-07)
- O mapa Wired passou a ter nove nós em três níveis, com ligações hierárquicas, destaque do caminho e estados distintos para nós locais e borda selada.
- Clique nos nós e links da Navi seleciona destinos; hover realça nós/rotas, setas navegam entre níveis e Enter registra a confirmação contextual.
- A seleção sincroniza Navi, Psyche, log de eventos e indicador da barra; o código de referência inspirou a interação, sem portar rotinas ou dependências de PlayStation/PsyQ.
- `make -j2` compila os componentes novos sem avisos; `make install DESTDIR=...` validado. Sessão completa testada em Xvfb 1024×768, incluindo clique, navegação por teclado e atualização sincronizada dos painéis.
- Atualizados o vídeo silencioso de inicialização/interação (H.264, 1024×768, 20 fps, 21 s) e as prévias estáticas.

## Hub orbital inspirado na interface PS1 (2026-12-07)
- A composição anterior de janelas demonstrativas foi substituída por um hub de tela cheia com retrato central, nove nós de arquivo orbitais, códigos curtos, HUD Site/Level, cartão de dados e painel de sistema.
- A animação de boot agora termina com uma prévia progressiva desse mesmo mapa; o rótulo final mudou para `NODE MAP / READY`.
- O retrato é redimensionado por vizinho mais próximo junto à área virtual; validado em 1024×768, 1280×720 e 1920×1080.
- Testada a sessão completa em Xvfb: teclado, hover, clique duplo, Enter, Esc, F1, energia com `LAINSHELL_DRY=1`, abertura de xterm e retorno ao hub. `make install DESTDIR=...` instalou os dois executáveis e os assets PPM.
- Recompilação completa concluída. O shell e a nova sequência de boot não geram avisos; os avisos `-Wdangling-else` restantes vêm de fontes C++ herdados.
- Atualizados vídeo H.264 silencioso (1024×768, 20 fps, 22 s), prévias PNG, folha de contato e documentação. Os nomes/metadados dos nove arquivos são demonstrativos; nenhum código ou asset de PlayStation/PsyQ foi portado.

## LainNav como interface da sessao
- `shell/lainnav.c`: cilindro 3D por software, blocos que orbitam e giram, camera que persegue o bloco selecionado, 13 niveis (Env + 12 categorias, ciclo Env-fim-inicio), leitura de pastas reais, abertura de arquivos, painel de sistema, modo `--desktop` em tela cheia.
- `lainwm-session` sobe `lainnav --desktop` (LAINWM_SHELL=lainshell volta ao hub antigo).
- Testado: compila; sessao em Xvfb 1024x768 com o lainwm rodando; teclas enviadas por XSendEvent; confirmacao do painel de sistema (modo DRY).
- Nao testado: hardware real, multi-monitor, foco do teclado com varios aplicativos abertos, xdg-open, abertura (boot) combinada com o lainnav.

- Mouse no LainNav: clique seleciona (bloco ou nivel na escada), duplo clique abre, hover destaca; cliques no painel de sistema. Testado por harness (selecao, duplo clique, escada, menu); nao testado com mouse real.

- LainNav: 15 fps, escala 3x fixa, pausa quando ha janela de aplicativo visivel (o LainWM usa molduras override-redirect, entao o filtro e por tamanho/posicao, ignorando a barra de ferramentas).

- LainNav: arquivo de configuracao persistente (~/.config/lainnav/config) para wired/term/open/reboot/poweroff/quit/root/tda/scale; modelo em data/lainnav.conf.example. Testado por harness (leitura, aspas, ambiente vence).

- LainNav: F2 = atalhos de executaveis criados pelo usuario (nome + comando, persistentes); F1 ganha "DEFINIR NAVEGADOR" (entrada de texto, grava no config). Testado por harness (criar, recarregar, apagar, gravar navegador) e por capturas dos paineis; nao testado com teclado real.

- LainNav: modo facil de atalhos (lista de .desktop com icone PNG proprio, navegador de arquivos, nome, destino F2/F1). Novo shell/pngmini.h (inflate + PNG). Testado por harness com os .desktop do ambiente (LibreOffice, ImageMagick, Vim) e leitor de PNG contra RGBA/RGB/paleta/cinza/16 bits/1-2 bits; entrelacado cai em "?". Nao testado na maquina do usuario.

- LainNav: falhas de atalhos/arquivos visiveis (mensagem FALHOU + ~/.cache/lainnav/last.log); SIGCHLD agora tratado com waitpid. Testado por harness (comando inexistente, erro com saida, sucesso).

## Correcoes: teclado no Brave e modo facil (2026-12-12)
- **Brave/navegador sem teclado**: o padrao `data/lainwmrc` trazia `focusNewWindows: False`, entao a janela nova
  (Brave, qualquer app) abria sem foco de teclado, e o LainNav (desktop em tela cheia) puxava o foco de volta a cada
  `EnterNotify`. Agora: `focusNewWindows: True`; o LainNav so toma o foco ao passar o mouse se NAO houver janela de
  aplicativo visivel (clique no desktop ainda pede foco) e, quando o ultimo app fecha, o foco volta a ele.
- `lainwm-session` migra uma unica vez o `~/.config/lainwm/rc` antigo (marcador `rc.focusfix`): troca
  `focusNewWindows` para True e remove um `session.menuFile` que apontava para /tmp (causava "No such file or directory").
- **Modo facil**: o comando lido do `.desktop` do Flatpak (Brave) saia com `@@u  @@` soltos; os marcadores agora sao removidos.
  A busca de apps passou a respeitar `XDG_DATA_HOME`/`XDG_DATA_DIRS` e inclui Snap e Nix, alem das pastas antigas.
- **DEFINIR NAVEGADOR** (F1 > DEFINIR NAVEGADOR > FACIL) nao pede mais o nome: escolher o app ja salva.
- Aviso na tela quando a lista de atalhos (64) esta cheia. `make uninstall` agora remove tambem o `lainnav`.
- Testado em Xvfb com um cliente que imprime quem tem o foco (antes: foco no LainNav quando o mouse estava fora da janela
  nova; depois: foco no app nos tres casos: mouse sobre a janela, fora dela e app em tela cheia) e com `.desktop` no estilo
  do Brave (deb, Flatpak e Snap) por envio de teclas. NAO testado com o Brave de verdade nem teclado fisico.

## Instalador automatico (2026-12-12)
- `install.sh`: um comando (`sh install.sh`) instala dependencias (Void: xbps-install, com atualizacao do xbps se ele pedir;
  Debian/Ubuntu: apt), compila como usuario normal, instala com sudo/doas so onde precisa, liga a sessao em /usr/share/xsessions,
  roda `lainnav --init` e cria ~/.xinitrc (usa dbus-run-session; nao sobrescreve um existente). Opcoes: --user, --prefix, --no-deps,
  --no-xinitrc, --dry-run, --uninstall. Testado com xbps-install falso (inclusive o caminho "xbps precisa atualizar"), instalacao em
  prefixo de teste, segunda execucao e desinstalacao. NAO testado: xbps-install real num Void de verdade.

## Apelidos dos nos (2026-12-12)
- No LainNav, **N** renomeia o no selecionado (ate 7 letras; vazio volta ao nome original). Fica em `~/.config/lainnav/nos`
  (`caminho | APELIDO`), so muda o rotulo do bloco: o arquivo real nao e tocado. Vale para arquivos e pastas reais (nao para
  Env, Sskn ou slots vazios). Testado em Xvfb com teclas reais; NAO testado em hardware.

## Nos com comando de terminal (2026-12-12)
- **C** num slot vazio: pede o nome do no e o comando de terminal; grava `NOME.cmd` na pasta real da categoria
  (ex.: `~/Dia/Brave.cmd`). **C** num no `.cmd` edita o comando. **Enter** num `.cmd` (em qualquer categoria) executa a
  primeira linha que nao comeca com `#`; falhas aparecem como `FALHOU <codigo>` como nos atalhos. Nao vale em Env, Sskn e Tda.
- E texto puro: da para criar/editar o `.cmd` a mao. Testado em Xvfb (criar, gravar e executar com LAINNAV_DRY).

## Xa0 - arquivos ocultos (2026-12-12)
- **Alt+L** entra no Xa0; **Alt+A** (ou Alt+L, ou Esc) sai. Visao propria do cilindro: so a pasta `~/.xa0` (criada com modo 0700), sem os outros
  niveis, sem a escada e com a imagem "corrompida" (faixas deslocadas, ruido, linhas queimadas). Aceita qualquer arquivo; Enter abre
  (`xdg-open`/`LAINNAV_OPEN`), pastas navegam com Enter/Backspace, N apelida. Nao aparece em F1, na escada nem nos 13 niveis.
- Usa o palco do nivel Sskn so enquanto esta aberto; ao sair, o Sskn volta reservado e vazio.
- ATENCAO: e so esconder (pasta oculta + atalho), NAO e criptografia. Teste: `lainnav --xa0 --shot x.ppm`.

## Instalador: deixa como padrao (2026-12-12)
- `sh install.sh` agora, alem de instalar, define o LainWM como sessao padrao: `~/.xinitrc` e `~/.xsession` (backup unico em
  `*.bak-lainwm`), `~/.dmrc`, `/etc/lightdm/lightdm.conf.d/50-lainwm.conf` e `XSession=` no AccountsService, quando existirem.
- `--autostart`: bloco marcado em `~/.profile` (e `.bash_profile`/`.zprofile` se existirem) que roda `startx` no TTY1.
- `--no-default` volta ao comportamento antigo (nao mexe em configuracoes existentes). `--uninstall` restaura os backups e
  remove o autostart e os arquivos criados. Idempotente (segunda execucao nao duplica nada nem sobrescreve o backup original).
- Testado: xbps falso, backups, lightdm/AccountsService simulados, autostart, segunda execucao, desinstalacao com restauracao e
  subida da sessao instalada em Xvfb. NAO testado: Void real, SDDM/GDM reais.

## Chromium/Brave como root (2026-12-12)
- **FALHOU 1 ao abrir o Brave como root**: Chromium/Brave/Chrome/Vivaldi/Opera/Edge recusam rodar como root sem `--no-sandbox`.
  Agora, quando o LainNav roda como root, `run_cmd` (F1, F2, nos `.cmd`, modo facil e manual) acrescenta `--no-sandbox` ao
  comando desses navegadores (programa ou id Flatpak, ex.: `com.brave.Browser`). So mexe em comandos simples (sem `; | & < > ``
  nem aspas abertas) e nunca duplica a opcao. Desliga com `LAINNAV_NO_AUTOSANDBOX=1`. A primeira linha do `last.log` mostra o
  comando que realmente rodou.
- A mensagem `FALHOU` passou a tirar o prefixo `[pid:tid:data:ERROR:arquivo.cc(n)]` dos logs do Chromium e mostrar o texto
  do erro (antes aparecia so o prefixo cortado).
- Testado em Xvfb como root com um "brave" falso que imita o erro do Chromium: sem a correcao aparece `FALHOU 1: RUNNING AS ROOT
  WITHOUT --NO-SANDBOX`; com ela o comando roda com `--no-sandbox`. NAO testado com o Brave de verdade.

## Trocar de versao: lainwm-update (2026-12-13)
- Novo `lainwm-update <zip|tar.gz|pasta> [opcoes do install.sh]` (instalado em PREFIX/bin): extrai, acha o `install.sh`,
  reinstala no mesmo prefixo e mantem toda a configuracao do usuario. Serve para versao mais nova ou mais antiga.
- `install.sh`: agora faz `make clean` antes de compilar (binarios velhos que vieram no zip nao sao reaproveitados), mostra
  `Versao: antiga -> nova`, tem `--reset-config` (guarda `~/.config/lainwm/rc` em `rc.bak-DATA`) e instala `unzip`.
  Corrigido o caminho do proprio script ao reiniciar com sudo (usava `$0` relativo depois do `cd`).
- Testado como root: A -> B por zip com nome de pasta com espaco, lainnav da versao A em execucao durante a troca (sem "Text file
  busy"), binario velho no zip (recompilado), configs e `.cmd` preservados, `--reset-config`, atualizacao por pasta, erros de
  arquivo/formato e `--uninstall`. NAO testado: Void real.
