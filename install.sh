#!/bin/sh
# LainWM - instalador automatico.  Uso (como usuario normal, ele pede sudo/doas sozinho):
#
#     sh install.sh
#
# Faz tudo sozinho: instala as dependencias (Void: xbps-install; Debian/Ubuntu: apt), compila, instala,
# registra a sessao "LainWM" e DEIXA COMO PADRAO:
#   - startx / ~/.xinitrc e ~/.xsession abrem o LainWM (backup do arquivo antigo em *.bak-lainwm)
#   - ~/.dmrc e AccountsService (gdm/lightdm/lxdm) e LightDM passam a usar o LainWM como sessao padrao
#   - cria as pastas do LainNav na sua HOME
#
# Para TROCAR/ATUALIZAR de versao sem perder configuracoes, depois de instalado:  lainwm-update LAIN.zip
#
# Opcoes:
#   --reset-config  guarda o seu ~/.config/lainwm/rc (rc.bak-DATA) e volta ao rc padrao da versao nova
#   --autostart     ao logar no TTY1 ja abre o ambiente grafico (startx) sozinho
#   --autologin     (Void/runit) o TTY1 entra sozinho com o seu usuario, sem pedir login: com --autostart, a maquina liga direto no LainWM
#   --no-default    instala, mas NAO mexe nas suas configuracoes de sessao (so cria ~/.xinitrc se nao existir)
#   --prefix DIR    onde instalar (padrao /usr/local)
#   --user          instala em ~/.local, sem root (ainda instala as dependencias, se faltarem, com sudo/doas)
#   --compat        tambem instala as dependencias para apps GTK/Qt/Electron/Chromium/SDL/OpenGL/audio (lainwm-compat install)
#   --no-deps       nao mexe em pacotes do sistema
#   --no-xinitrc    nao cria nem altera ~/.xinitrc e ~/.xsession
#   --dry-run       so mostra o que faria
#   --uninstall     remove o LainWM e desfaz o "padrao" (restaura os backups)
set -eu
SELF="$(readlink -f "$0")"
cd "$(dirname "$SELF")"

PREFIX=/usr/local; DEPS=1; DRY=0; ACTION=install; XINITRC=1; DEFAULT=1; AUTOSTART=0; RESETCFG=0; AUTOLOGIN=0; COMPAT=0
ARGS="$*"
MARK="criado pelo instalador do LainWM"
SESSION=lainwm                                  # nome do lainwm.desktop (sem .desktop)

say()  { printf '==> %s\n' "$*"; }
warn() { printf 'AVISO: %s\n' "$*" >&2; }
die()  { printf 'ERRO: %s\n' "$*" >&2; exit 1; }
run()  { if [ "$DRY" = 1 ]; then printf '[dry-run] %s\n' "$*"; else "$@"; fi; }

while [ $# -gt 0 ]; do
  case "$1" in
    --prefix)    [ $# -ge 2 ] || die "--prefix precisa de um caminho"; PREFIX="$2"; shift ;;
    --user)      PREFIX="$HOME/.local" ;;
    --no-deps)   DEPS=0 ;;
    --no-xinitrc) XINITRC=0 ;;
    --no-default) DEFAULT=0 ;;
    --autostart) AUTOSTART=1 ;;
    --autologin) AUTOLOGIN=1; AUTOSTART=1 ;;
    --compat)    COMPAT=1 ;;
    --reset-config) RESETCFG=1 ;;
    --dry-run)   DRY=1 ;;
    --uninstall) ACTION=uninstall ;;
    -h|--help)   sed -n '2,/^set -eu/p' "$SELF" | sed '$d' | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) die "opcao desconhecida: $1 (use --help)" ;;
  esac
  shift
done

if [ "$(id -u)" = 0 ] && [ -n "${SUDO_USER:-}" ] && [ "${LAINWM_REEXEC:-}" != 1 ]; then
  say "Reiniciando como $SUDO_USER (o script pede root so quando precisa)"
  exec sudo -u "$SUDO_USER" -H env LAINWM_REEXEC=1 sh "$SELF" $ARGS
fi

ME="$(id -un)"

SUDO=""
if [ "$(id -u)" != 0 ]; then
  if command -v sudo >/dev/null 2>&1; then SUDO=sudo
  elif command -v doas >/dev/null 2>&1; then SUDO=doas
  fi
fi
as_root() {
  if [ "$(id -u)" = 0 ] || [ "$DRY" = 1 ]; then run "$@"
  elif [ -n "$SUDO" ]; then run "$SUDO" "$@"
  else die "preciso de root para: $* (instale sudo/doas ou rode como root)"
  fi
}
can_write() {                                   # o PREFIX (ou o pai mais proximo que existe) e gravavel?
  d="$PREFIX"
  while [ ! -e "$d" ]; do d="$(dirname "$d")"; done
  [ -w "$d" ]
}
if can_write; then INSTALL_AS=run; else INSTALL_AS=as_root; fi

root_write() {
  dest="$1"
  if [ "$DRY" = 1 ]; then echo "[dry-run] gravaria $dest"; cat >/dev/null; return 0; fi
  tmp="$(mktemp)"; cat > "$tmp"
  as_root mkdir -p "$(dirname "$dest")"
  as_root install -m 644 "$tmp" "$dest"
  rm -f "$tmp"
}
backup_once() { [ -e "$1.bak-lainwm" ] || run cp -p "$1" "$1.bak-lainwm"; }   # guarda so o PRIMEIRO original

session_script() {
  echo '#!/bin/sh'
  echo "# $MARK"
  echo "if command -v dbus-run-session >/dev/null 2>&1; then exec dbus-run-session \"$PREFIX/bin/lainwm-session\"; fi"
  echo "exec \"$PREFIX/bin/lainwm-session\""
}
put_session_file() {
  f="$1"
  if [ -e "$f" ] && ! grep -q "$MARK" "$f" 2>/dev/null; then
    if grep -q lainwm-session "$f" 2>/dev/null; then say "$f ja abre o LainWM"; return 0; fi
    if [ "$DEFAULT" = 1 ]; then
      say "Backup: $f -> $f.bak-lainwm"; backup_once "$f"
    else
      warn "voce ja tem $f; nao mexi nele. Para usar o LainWM, deixe como ultima linha: exec $PREFIX/bin/lainwm-session"
      return 0
    fi
  fi
  if [ "$DRY" = 1 ]; then echo "[dry-run] gravaria $f (exec $PREFIX/bin/lainwm-session)"; return 0; fi
  session_script > "$f"; chmod +x "$f"
  say "$f agora abre o LainWM"
}
AUTOSTART_BEGIN="# >>> lainwm autostart ($MARK) >>>"
AUTOSTART_END="# <<< lainwm autostart <<<"
profile_files() {                               # perfis de login que existem (e ~/.profile sempre)
  echo "$HOME/.profile"
  [ -e "$HOME/.bash_profile" ] && echo "$HOME/.bash_profile"
  [ -e "$HOME/.zprofile" ] && echo "$HOME/.zprofile"
  return 0
}

if [ "$ACTION" = uninstall ]; then
  say "Removendo o LainWM de $PREFIX"
  $INSTALL_AS make uninstall PREFIX="$PREFIX"
  if [ -L /usr/share/xsessions/lainwm.desktop ]; then as_root rm -f /usr/share/xsessions/lainwm.desktop; fi
  say "Desfazendo o padrao de sessao"
  for f in "$HOME/.xinitrc" "$HOME/.xsession" "$HOME/.dmrc"; do
    if [ -e "$f" ] && grep -q "$MARK" "$f" 2>/dev/null; then
      if [ -e "$f.bak-lainwm" ]; then run mv -f "$f.bak-lainwm" "$f"; say "restaurado: $f"
      else run rm -f "$f"; say "removido: $f"; fi
    fi
  done
  for f in $(profile_files); do
    if [ -e "$f" ] && grep -qF "$AUTOSTART_BEGIN" "$f" 2>/dev/null; then
      run sed -i "/^# >>> lainwm autostart/,/^# <<< lainwm autostart/d" "$f"; say "autostart removido de $f"
    fi
  done
  GCONF=/etc/sv/agetty-tty1/conf
  if [ -f "$GCONF" ] && grep -q "$MARK" "$GCONF" 2>/dev/null; then
    if [ -e "$GCONF.bak-lainwm" ]; then as_root mv -f "$GCONF.bak-lainwm" "$GCONF"; say "restaurado: $GCONF"; else as_root rm -f "$GCONF"; say "removido: $GCONF"; fi
  fi
  if [ -f /etc/lightdm/lightdm.conf.d/50-lainwm.conf ]; then as_root rm -f /etc/lightdm/lightdm.conf.d/50-lainwm.conf; fi
  AS="/var/lib/AccountsService/users/$ME"
  if [ -f "$AS" ] && grep -q "^XSession=$SESSION\$" "$AS" 2>/dev/null; then as_root sed -i "/^XSession=$SESSION\$/d" "$AS"; fi
  say "Pronto. Seus dados (~/.config/lainwm, ~/.config/lainnav e as pastas Lda, Dia...) foram mantidos."
  exit 0
fi

if [ "$DEPS" = 1 ]; then
  if command -v xbps-install >/dev/null 2>&1; then
    say "Void Linux: instalando dependencias"
    PKGS="gcc make pkg-config libX11-devel libXext-devel libXinerama-devel libXrandr-devel xorg-minimal xinit xrdb xterm xorg-fonts xdg-utils dbus unzip"
    if ! as_root xbps-install -Sy $PKGS; then
      say "O xbps precisa se atualizar antes; atualizando e tentando de novo"
      as_root xbps-install -Syu xbps
      as_root xbps-install -Sy $PKGS
    fi
  elif command -v apt-get >/dev/null 2>&1; then
    say "Debian/Ubuntu: instalando dependencias"
    as_root apt-get update
    as_root apt-get install -y build-essential pkg-config libx11-dev libxext-dev libxinerama-dev libxrandr-dev xterm x11-xserver-utils xfonts-base xinit xdg-utils dbus-x11 unzip
  else
    warn "gerenciador de pacotes desconhecido: instale gcc, make, pkg-config e os -dev de X11, Xext (e opcionalmente Xinerama, Xrandr), xterm e xinit; depois rode de novo com --no-deps"
  fi
fi
if [ "$COMPAT" = 1 ] && [ "$ACTION" = install ]; then
  say "Compatibilidade: instalando dependencias para apps GTK/Qt/Electron/Chromium/SDL/audio"
  if [ "$DRY" = 1 ]; then printf '[dry-run] sh shell/lainwm-compat install\n'; else sh shell/lainwm-compat install || warn "alguns pacotes de compatibilidade nao instalaram (veja 'lainwm-compat doctor')"; fi
fi
for c in gcc make pkg-config; do
  [ "$DRY" = 1 ] || command -v "$c" >/dev/null 2>&1 || die "falta o programa '$c' (rode sem --no-deps)"
done

OLDV=""
[ -x "$PREFIX/bin/lainwm" ] && OLDV="$("$PREFIX/bin/lainwm" -version 2>/dev/null | head -1 || true)"
JOBS="$(nproc 2>/dev/null || echo 2)"
say "Compilando do zero ($JOBS processos)"       # make clean: binarios velhos que vieram no zip nao podem ser reaproveitados
run make clean >/dev/null 2>&1 || true
run make -j"$JOBS"
say "Instalando em $PREFIX"
$INSTALL_AS make install PREFIX="$PREFIX"

if [ "$DRY" != 1 ]; then
  NEWV="$("$PREFIX/bin/lainwm" -version 2>/dev/null | head -1 || true)"
  if [ -n "$OLDV" ]; then say "Versao: ${OLDV:-?}  ->  ${NEWV:-?}"; else say "Versao instalada: ${NEWV:-?}"; fi
fi

if [ "$PREFIX" != /usr ] && [ -d /usr/share/xsessions ]; then
  as_root ln -sf "$PREFIX/share/xsessions/lainwm.desktop" /usr/share/xsessions/lainwm.desktop
fi

say "Criando as pastas do LainNav em $HOME"
if [ "$DRY" = 1 ]; then echo "[dry-run] $PREFIX/bin/lainnav --init"; else "$PREFIX/bin/lainnav" --init >/dev/null; fi

if [ "$RESETCFG" = 1 ]; then
  RC="$HOME/.config/lainwm/rc"
  if [ -e "$RC" ]; then
    BK="$RC.bak-$(date +%Y%m%d-%H%M%S)"
    say "Guardando seu rc antigo em $BK; o rc padrao da versao nova sera usado na proxima sessao"
    run mv "$RC" "$BK"; run rm -f "$RC.focusfix"
  fi
fi

if [ "$XINITRC" = 1 ]; then
  if [ "$DEFAULT" = 1 ]; then
    put_session_file "$HOME/.xinitrc"           # startx
    put_session_file "$HOME/.xsession"          # xdm/lxdm/lightdm "default"/Xsession
  elif [ ! -e "$HOME/.xinitrc" ]; then
    put_session_file "$HOME/.xinitrc"
  else
    put_session_file "$HOME/.xinitrc"           # so avisa (DEFAULT=0 nunca sobrescreve)
  fi
fi

if [ "$DEFAULT" = 1 ]; then
  if [ -e "$HOME/.dmrc" ] && ! grep -q "$MARK" "$HOME/.dmrc" 2>/dev/null; then say "Backup: ~/.dmrc -> ~/.dmrc.bak-lainwm"; backup_once "$HOME/.dmrc"; fi
  if [ "$DRY" = 1 ]; then echo "[dry-run] gravaria ~/.dmrc (Session=$SESSION)"
  else printf '# %s\n[Desktop]\nSession=%s\n' "$MARK" "$SESSION" > "$HOME/.dmrc"; fi
  if [ -d /etc/lightdm ]; then
    say "LightDM: LainWM como sessao padrao"
    printf '# %s\n[Seat:*]\nuser-session=%s\n' "$MARK" "$SESSION" | root_write /etc/lightdm/lightdm.conf.d/50-lainwm.conf
  fi
  if [ -d /var/lib/AccountsService/users ]; then
    AS="/var/lib/AccountsService/users/$ME"
    say "AccountsService: LainWM como sessao de $ME"
    if [ -f "$AS" ] && grep -q '^XSession=' "$AS"; then as_root sed -i "s/^XSession=.*/XSession=$SESSION/" "$AS"
    elif [ -f "$AS" ]; then as_root sed -i "/^\\[User\\]/a XSession=$SESSION" "$AS"
    else printf '[User]\nXSession=%s\nSystemAccount=false\n' "$SESSION" | root_write "$AS"; fi
  fi
fi

if [ "$AUTOSTART" = 1 ]; then
  say "Autostart: no TTY1 o ambiente grafico abre sozinho depois do login"
  for f in $(profile_files); do
    if [ -e "$f" ] && grep -qF "$AUTOSTART_BEGIN" "$f" 2>/dev/null; then continue; fi
    if [ "$DRY" = 1 ]; then echo "[dry-run] acrescentaria o bloco de autostart em $f"; continue; fi
    {
      echo ""
      echo "$AUTOSTART_BEGIN"
      echo 'if [ -z "${DISPLAY:-}" ] && [ -z "${WAYLAND_DISPLAY:-}" ] && [ "$(tty 2>/dev/null)" = /dev/tty1 ] && command -v startx >/dev/null 2>&1; then'
      echo '  exec startx'
      echo 'fi'
      echo "$AUTOSTART_END"
    } >> "$f"
  done
fi

if [ "$AUTOLOGIN" = 1 ]; then
  GCONF=/etc/sv/agetty-tty1/conf
  if [ -d /etc/sv/agetty-tty1 ]; then
    say "Autologin: TTY1 entra sozinho como $ME (backup em $GCONF.bak-lainwm)"
    if [ "$DRY" = 1 ]; then echo "[dry-run] gravaria $GCONF"
    else
      if [ -f "$GCONF" ] && [ ! -e "$GCONF.bak-lainwm" ] && ! grep -q "$MARK" "$GCONF" 2>/dev/null; then as_root cp -p "$GCONF" "$GCONF.bak-lainwm"; fi
      printf '# %s\nif [ -x /sbin/agetty -o -x /bin/agetty ]; then\n  GETTY_ARGS="--noclear --autologin %s"\nfi\nBAUD_RATE=38400\nTERM_NAME=linux\n' "$MARK" "$ME" | root_write "$GCONF"
    fi
  else
    warn "--autologin: nao achei /etc/sv/agetty-tty1 (so Void/runit). Com systemd use: systemctl edit getty@tty1  (ExecStart=-/sbin/agetty --autologin $ME --noclear %I \$TERM)"
  fi
fi

say "LainWM instalado."
if [ "$DEFAULT" = 1 ]; then
  echo "  Ja e o padrao: startx abre o LainWM; gerenciadores de login (LightDM/AccountsService) tambem."
  echo "  No SDDM/GDM sem AccountsService, escolha \"LainWM\" uma vez na tela de login (eles lembram)."
fi
if [ "$AUTOSTART" = 1 ]; then
  echo "  Autostart ligado: faca logout/login no TTY1 e o LainWM abre sozinho."
else
  echo "  Para entrar: saia da sessao grafica atual, va a um TTY e rode:  startx"
  echo "  (para abrir sozinho ao logar no TTY1, rode de novo com --autostart)"
fi
echo "  Se o startx reclamar de permissao no Void, ative os servicos dbus e elogind:"
echo "    sudo ln -s /etc/sv/dbus /var/service/ && sudo ln -s /etc/sv/elogind /var/service/"
echo "  Para remover e restaurar tudo:  sh install.sh --uninstall"
