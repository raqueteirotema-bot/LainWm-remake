# LainWM Modern 1.0 Alpha

Gerenciador de janelas X11 do LainBR, baseado no Blackbox. A antiga composição de janelas demonstrativas foi substituída por um hub de navegação em tela cheia, inspirado na interface de arquivos e nós orbitais de *Serial Experiments Lain* para PlayStation e na referência interativa enviada pelo usuário.

O projeto contém `lainwm` (gerenciador em C++98/Xlib), `lainshell` (hub interativo em C/Xlib), `shell/boot_sequence.c` (abertura cinematográfica), `lainwm-session` e dois recursos PPM: a arte de boot e o retrato central.

O hub oferece nove entradas de demonstração, navegação por teclado e mouse, cartões informativos e um painel de sistema. Os nomes e metadados são exemplificativos: a interface não executa o jogo, não inclui uma ROM e não incorpora código ou assets específicos de PlayStation/PsyQ. A arte central foi derivada de uma imagem compartilhada no projeto. A abertura dura cerca de 14,5 segundos e termina com uma prévia orbital do hub.

## Dependências

**Void Linux**

```sh
sudo xbps-install -S gcc make pkg-config libX11-devel libXext-devel \
  libXinerama-devel libXrandr-devel xterm xorg-fonts xorg-server-xephyr xinit
```

**Ubuntu / Debian**

```sh
sudo apt install build-essential pkg-config libx11-dev libxext-dev \
  libxinerama-dev libxrandr-dev xterm xfonts-base xserver-xephyr xinit
```

`libXinerama` e `libXrandr` são opcionais para múltiplos monitores; o `make` detecta se estão disponíveis. Para desativá-los: `make XINERAMA=0 XRANDR=0`.

## Instalação automática (Void Linux)

Extraia o projeto, entre na pasta e rode, como usuário normal (ele pede `sudo`/`doas` sozinho):

```sh
sh install.sh
```

Um comando só: instala as dependências com `xbps-install` (no Debian/Ubuntu usa `apt`), compila, instala em `/usr/local`,
registra a sessão "LainWM" **e deixa como padrão**: `~/.xinitrc` e `~/.xsession` passam a abrir o LainWM (o arquivo antigo
vira `*.bak-lainwm`), e `~/.dmrc`, LightDM e AccountsService (GDM/LightDM/LXDM) usam o LainWM como sessão padrão. Também cria
as pastas do LainNav na sua HOME. Depois é só rodar `startx` num TTY.

Para já abrir o ambiente gráfico sozinho ao logar no TTY1: `sh install.sh --autostart`.

Opções: `--autostart`, `--no-default` (instala sem mexer nas suas configurações de sessão), `--user` (instala em `~/.local`),
`--prefix DIR`, `--no-deps`, `--no-xinitrc`, `--dry-run` (só mostra os passos) e `--uninstall` (remove e restaura os backups).
No SDDM, escolha "LainWM" uma vez na tela de login (ele lembra a escolha).

## Trocar ou atualizar a versão (sem perder configurações)

Depois de instalado, o comando `lainwm-update` troca a versão a partir de um `.zip`, `.tar.gz` ou pasta, reinstalando no mesmo
lugar. Serve para versão mais nova ou mais antiga:

```sh
lainwm-update ~/Downloads/LAIN.zip
```

Ele extrai, compila do zero (binários velhos que vieram no zip são ignorados), instala e mostra `Versão: antiga -> nova`. Suas
configurações não são tocadas: `~/.config/lainwm`, `~/.config/lainnav` (atalhos, apelidos, config), os nós `.cmd` e as pastas
Lda, Dia etc. Para usar a versão nova, saia da sessão (F1 > SAIR DA SESSAO) e entre de novo. Qualquer opção do `install.sh` pode
vir depois do arquivo. Para também voltar ao `rc` padrão do WM da versão nova (o seu fica guardado em `rc.bak-DATA`):
`lainwm-update LAIN.zip --reset-config`. Sem o `lainwm-update` (primeira vez), basta rodar `sh install.sh` na pasta nova.

## Compilar e instalar

```sh
make -j2
sudo make install
```

Para instalar em `~/.local` sem privilégios:

```sh
make install PREFIX="$HOME/.local"
```

Os executáveis e o script de sessão ficam em `PREFIX/bin`; menu, tema, configuração padrão e imagens vão para `PREFIX/share/lainwm`. A sessão gráfica é instalada em `PREFIX/share/xsessions`.

Para validar a instalação sem alterar o sistema:

```sh
make install DESTDIR=/tmp/lainwm-stage PREFIX=/usr/local
```

Outros alvos: `make debug`, `make uninstall` e `make clean`.

## Testar numa janela separada

Compile e inicie um servidor X aninhado para não substituir a sessão gráfica atual:

```sh
Xephyr :1 -screen 1024x768 &
DISPLAY=:1 ./shell/lainwm-session
```

A tela de referência virtual é 1024×768. O layout e o retrato são redimensionados para outras resoluções, preservando a proporção e centralizando a área de desenho.

## Iniciar uma sessão

- **Pelo terminal TTY:** encerre a sessão gráfica, mude para um TTY e rode `startx /usr/local/bin/lainwm-session`.
- **Pelo login gráfico:** instale `lainwm.desktop` em `PREFIX/share/xsessions` e selecione “LainWM” na tela de login.

O boot leva cerca de 14,5 segundos e termina no mapa orbital. Para ignorar a animação, use `lainshell --no-welcome`. O terminal não abre automaticamente; `lainshell --terminal` o solicita. Também existem `--no-terminal` e o argumento legado `--no-navi`, que oculta o retrato central.

## Controles do hub

- **Setas** ou **A/D:** percorrer os nós; o mouse também seleciona ao passar sobre um nó.
- **Enter** ou **Espaço:** abrir o cartão do nó selecionado. Um duplo clique também abre o cartão.
- **Esc:** fechar o cartão e voltar ao mapa.
- **F1** ou **S:** abrir o painel de sistema. Setas selecionam uma opção, **Enter** executa e **Esc** fecha. O botão direito alterna esse painel.
- O painel oferece atalhos para terminal, arquivos e Wired, além das opções locais de Psyche/Config e energia.

A energia executa `poweroff` ou `reboot` por padrão. Para substituir esses comandos, defina `LAINSHELL_POWEROFF` e `LAINSHELL_REBOOT`. Para testar o menu sem executar ações de energia, inicie com `LAINSHELL_DRY=1`.

## Configuração e dados

As opções do gerenciador e do tema ficam em `~/.config/lainwm/rc`; o padrão é copiado na primeira execução. O menu do Blackbox está em `data/menu`, e os estilos em `data/styles`. Arquivos de estilo podem executar comandos por `rootCommand`; revise temas de terceiros antes de usá-los.

Os cinco comandos do painel são configuráveis em `~/.lainshellrc`, um por linha, na ordem Terminal, Arquivos, Wired, Psyche e Config. Linhas em branco mantêm os comandos padrão. Exemplo:

```text
xterm -fn fixed -fg '#d7d8e6' -bg '#05050c'
xdg-open .
xdg-open https://lainarchive.com/
```

A imagem de boot pode ser substituída por outra imagem PPM P6 RGB de 8 bits em `data/backgrounds/lain-boot.ppm`; o retrato do hub fica em `data/backgrounds/lain-avatar.ppm`. Os recursos instalados também podem ser encontrados em `LAINWM_DATADIR/backgrounds`. Se o retrato faltar, o programa usa uma órbita abstrata.

O menu do Blackbox continua disponível em `data/menu`, com estilos em `data/styles`; no hub, o botão direito abre o painel de sistema. `@DATADIR@` e `~/` são aceitos nos caminhos do menu. `lainwm -version` informa o diretório de dados detectado.

## Pesquisa e compatibilidade

A interface é uma implementação independente inspirada pela organização visual do hub; não reutiliza código do jogo nem promete conteúdo jogável.

Licenças: os fontes herdados do Blackbox mantêm os avisos de copyright originais de Brad Hughes. A referência visual de *Serial Experiments Lain* pertence aos respectivos titulares; este projeto é uma interface independente para LainWM.

## LainNav: a interface da sessão (cilindro)

A partir desta versão a sessão sobe `lainnav --desktop` no lugar do `lainshell` (para voltar ao hub antigo: `LAINWM_SHELL=lainshell lainwm-session`). O LainWM continua sendo o gerenciador de janelas; o LainNav é o desktop, em tela cheia, atrás das janelas.

- Cilindro de 13 níveis: **Env** (nível 00, avisos de que nada é oficial) e uma categoria por nível: Lda, Tda, Cou, Dia, TaK, Dc1, Ekm, Ere, Eda, Sskn (reservado), GaTE, P2. Subir do último nível volta ao Env: ele fica no início e no fim.
- Cada nível lê a pasta real `~/<Prefixo>` (`LAINNAV_ROOT` ou `--root` mudam a raiz; `lainnav --init` cria o esqueleto). Tda é `/var/lib/lainrs/Tda` (RESTRITO sem permissão). Cou também lê `/usr/lib/lainrs/Cou`; Eda, `/etc/lainrs/Eda`.
- Teclas: **setas** mover/trocar de nível, **PgUp/PgDn** páginas (8 blocos por vez), **Enter** entra em pasta ou abre o arquivo (Cou executa; o resto vai para `LAINNAV_OPEN`, padrão `xdg-open`), **Backspace** volta, **R** relê, **Tab** segue relação (mesmo nome em outra categoria), **F1** ou botão direito abre o painel de sistema (terminal, Wired, reiniciar, desligar, sair da sessão; os três últimos pedem confirmação), **clique** seleciona o bloco (a escada de níveis à esquerda também é clicável), **duplo clique** abre, o bloco sob o ponteiro ganha cantoneiras fracas, roda do mouse troca de nível, **Ctrl+Q** encerra a sessão.
- Comandos do painel: `LAINNAV_TERM`, `LAINNAV_WIRED`, `LAINNAV_REBOOT`, `LAINNAV_POWEROFF`, `LAINNAV_QUIT` (padrão `pkill -x lainwm`). `LAINNAV_DRY=1` só imprime os comandos.
- `lainnav --demo` usa nomes de exemplo; `lainnav` sem `--desktop` abre numa janela comum (Esc sai).
- Tudo é desenhado por software (320x240, 8 níveis de cinza, dithering) e escalado; nenhuma imagem do jogo é usada.

### Desempenho do LainNav
- 15 quadros por segundo (`FPS` no código) e escala inteira 3x (960x720; `LAINNAV_SCALE=2` etc. muda, e cai sozinha se a tela for menor).
- Com uma janela de aplicativo visível, a animação pausa (cerca de 0% de CPU) e volta ao fechar. A checagem roda a cada 0,4 s; cliques e teclas ainda redesenham um quadro.
- Medido num Xvfb 1920x1080: ~14% de um núcleo antes, ~5% animando agora, ~0% pausado.

### Configuração persistente do LainNav
Em vez de `export` (que só vale para o terminal onde foi digitado), crie `~/.config/lainnav/config` (ou `$LAINNAV_CONFIG`) com linhas `chave = valor`: `wired`, `term`, `open`, `reboot`, `poweroff`, `quit`, `root`, `tda`, `scale`. Há um modelo em `data/lainnav.conf.example`. Variáveis de ambiente já definidas têm prioridade sobre o arquivo. Como root, o arquivo é `/root/.config/lainnav/config`.

### Atalhos (F2) e navegador (F1)
- **F2** abre a lista de **atalhos**: cada um tem um nome que você escolhe e um comando ou caminho de executável. "+ NOVO ATALHO" pede o nome e depois o comando; Enter executa; **X** (duas vezes) apaga; clique também funciona. Ficam em `~/.config/lainnav/atalhos` (uma linha `nome | comando`, modelo em `data/lainnav.atalhos.example`).
- **F1** continua sendo o painel de sistema, com itens fixos. Só o navegador é configurável: "DEFINIR NAVEGADOR" pede o comando e grava `wired = ...` em `~/.config/lainnav/config`, valendo na hora e nas próximas sessões.

### Modo fácil de atalhos
Em F2 > "+ NOVO ATALHO" (ou F1 > "DEFINIR NAVEGADOR") escolha **FÁCIL**: o LainNav lista os aplicativos instalados lendo os `.desktop` (`/usr/share/applications`, `/usr/local/share/applications`, `~/.local/share/applications` e os exports do Flatpak), cada um com o **próprio ícone** (PNG, convertido para tons de cinza; leitor de PNG embutido em `shell/pngmini.h`, sem bibliotecas). Em **F1 > DEFINIR NAVEGADOR** escolher o app ja salva (sem pedir nome). A lista tambem le `XDG_DATA_DIRS`, Snap e Nix. Setas ou mouse escolhem, uma letra pula para o próximo app que começa com ela, "ESCOLHER ARQUIVO..." abre um navegador de pastas para qualquer executável. Depois você digita o nome e confirma o destino: **F2** (atalhos gerais) ou **F1** (navegador). Ícones SVG ou fora das pastas padrão aparecem como "?".

### Quando um atalho não abre
O erro agora aparece na tela: se o comando terminar com falha logo ao iniciar, o LainNav mostra `FALHOU <código>: <última linha do erro>` por alguns segundos. A saída completa do último comando fica em `~/.cache/lainnav/last.log` (primeira linha: o comando executado). Causas comuns: comando que não existe no PATH; navegador Chromium/Brave rodando como root sem `--no-sandbox` (como root o LainNav já acrescenta essa opção sozinho; `LAINNAV_NO_AUTOSANDBOX=1` desliga); Flatpak sem a sessão gráfica. Se o programa abrir e falhar depois, ou se um script iniciar outro processo e sair, o LainNav não percebe.

### Teclado nos aplicativos (foco)
Janelas novas recebem o foco do teclado (`focusNewWindows: True` em `~/.config/lainwm/rc`). O LainNav so retoma o foco quando
voce clica nele ou quando o ultimo aplicativo fecha. Se um rc antigo ainda tiver `focusNewWindows: False`, a sessao corrige uma vez.
