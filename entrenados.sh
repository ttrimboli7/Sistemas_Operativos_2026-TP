#!/bin/bash
# =============================================================================
#  entrenados.sh - Deploy y arranque de pruebas de EntrenadOS (SO UTN FRBA 2C2026)
#
#  Este archivo va en la RAÍZ del repo del TP. En CADA máquina:
#     git clone https://github.com/sisoputnfrba/tp-2026-2c-la-soneta.git   (usuario + token)
#     bash tp-2026-2c-la-soneta/entrenados.sh instalar   # commons + compilar
#  Las pruebas de la cátedra van dentro del repo, en entrenados-pruebas/
#  Desde ahí, todo se usa desde la carpeta de inicio (~) con ./entrenados.sh
#     ./entrenados.sh ips <IP_PLANIF> <IP_PLACA> <IP_STORAGE>   # IPs en todas las configs
#     ./entrenados.sh <modulo> <prueba> [variante] [extra]
#
#  Ejemplos:
#     ./entrenados.sh storage plani fifo
#     ./entrenados.sh placa plani fifo
#     ./entrenados.sh planificador plani fifo
#     ./entrenados.sh core plani 1          (el Core no lleva variante, solo el número)
#
#  Escribí ./entrenados.sh ayuda para ver todas las pruebas y variantes.
# =============================================================================

# ---------- Datos del grupo (revisar antes de la entrega) ----------
ORG="sisoputnfrba"
REPO_TP="tp-2026-2c-la-soneta"
RAMA_TP=""                     # vacío = rama por defecto. Ej: RAMA_TP="base_test"
REPO_PRUEBAS="entrenados-pruebas"
# -------------------------------------------------------------------

# Ubicación real del script (puede llamarse a través del acceso ~/entrenados.sh)
SCRIPT="$(readlink -f "$0")"
DIR_SCRIPT="$(dirname "$SCRIPT")"
if [ -d "$DIR_SCRIPT/planificador" ] && [ -d "$DIR_SCRIPT/utils" ]; then
  # El script está dentro del repo del TP: el TP es esa carpeta y el resto va al lado
  TP="$DIR_SCRIPT"
  BASE="$(dirname "$TP")"
else
  # El script está suelto: el TP se clona al lado del script
  BASE="$DIR_SCRIPT"
  TP="$BASE/$REPO_TP"
fi
# Las pruebas van dentro del repo del TP (entrenados-pruebas/). Si no están, se clonan al lado.
if [ -d "$TP/$REPO_PRUEBAS/entregas_finales" ]; then
  PRUEBAS="$TP/$REPO_PRUEBAS"
else
  PRUEBAS="$BASE/$REPO_PRUEBAS"
fi
EF="$PRUEBAS/entregas_finales"
ARCH_IPS="$BASE/.ips_entrenados"

rojo()  { echo -e "\e[1;31m$*\e[0m"; }
verde() { echo -e "\e[1;32m$*\e[0m"; }
azul()  { echo -e "\e[1;36m$*\e[0m"; }

ayuda() {
cat <<'EOF'
USO
  ./entrenados.sh instalar
  ./entrenados.sh ips <IP_PLANIFICADOR> <IP_PLACA> <IP_STORAGE>
  ./entrenados.sh compilar
  ./entrenados.sh actualizar     git pull + compilar (si hay que corregir código en la entrega)
  ./entrenados.sh <modulo> <prueba> [variante] [extra]

MODULOS
  storage | placa | planificador | core

PRUEBAS Y VARIANTES
  plani        fifo | rr | hrrn         (1 Core)
  memoria      lru | clockm             (2 Cores)
  servicios    -                        (2 Cores)
  storage      checkpoints | fslleno    (1 Core)
  journal      a | b                    (1 Core)
  estabilidad  -                        (Cores 1..4)

EXTRA
  core:          número de Core (1, 2, 3, 4), SIN variante. Ej: ./entrenados.sh core memoria 2
  storage:       "reinicio" -> levanta el Storage SIN borrar el volumen ni el journal
                 Ej: ./entrenados.sh storage journal a reinicio
  planificador:  "verificar" (solo journal) -> usa JOURNAL_VERIFICAR_A/B.asm
                 Ej: ./entrenados.sh planificador journal a verificar

OTROS
  ./entrenados.sh reportes <prueba> [variante]   muestra el reportes.log de esa prueba
  ./entrenados.sh log <archivo>  abre un log (planificador, placa, storage, core_1...) con less
  ./entrenados.sh logs           muestra dónde quedan los logs y reportes
  ./entrenados.sh matar          mata todos los módulos de esta máquina
EOF
}

# ---------------------------------------------------------------------------
instalar() {
  cd "$BASE" || exit 1

  azul "==> Instalando so-commons-library"
  if [ ! -d so-commons-library ]; then
    git clone https://github.com/sisoputnfrba/so-commons-library.git || { rojo "No se pudo clonar las commons"; exit 1; }
  fi
  # Se instala desde src/ (el install de la raíz corre tests que necesitan cspec)
  (cd so-commons-library/src && make && sudo make install) || { rojo "Falló la instalación de las commons"; exit 1; }

  azul "==> TP ($ORG/$REPO_TP)"
  if [ ! -d "$TP" ]; then
    read -r -s -p "Pegá el Personal Access Token de GitHub y apretá Enter: " TOKEN; echo
    RAMA_ARG=""
    [ -n "$RAMA_TP" ] && RAMA_ARG="-b $RAMA_TP"
    git clone $RAMA_ARG "https://x-access-token:${TOKEN}@github.com/${ORG}/${REPO_TP}.git" "$TP" \
      || { rojo "No se pudo clonar el TP (¿token vencido o sin permisos?)"; exit 1; }
    # No dejamos el token guardado en la VM
    git -C "$TP" remote set-url origin "https://github.com/${ORG}/${REPO_TP}.git"
    unset TOKEN
  else
    echo "Ya está en $TP (no se vuelve a clonar)"
  fi

  azul "==> Pruebas de la cátedra"
  if [ -d "$EF" ]; then
    echo "Ya están en $PRUEBAS"
  else
    git clone "https://github.com/${ORG}/${REPO_PRUEBAS}.git" "$PRUEBAS" \
      || { rojo "No se pudo clonar las pruebas"; exit 1; }
    EF="$PRUEBAS/entregas_finales"
  fi

  compilar
  [ -f "$ARCH_IPS" ] && aplicar_ips $(cat "$ARCH_IPS")

  # Acceso directo en la carpeta de inicio: ./entrenados.sh desde cualquier consola nueva
  if [ "$SCRIPT" != "$HOME/entrenados.sh" ]; then
    ln -sf "$SCRIPT" "$HOME/entrenados.sh"
    chmod +x "$SCRIPT" 2>/dev/null
    verde "==> Creado el acceso ~/entrenados.sh"
  fi
  verde "==> Listo. Ahora: ./entrenados.sh ips <IP_PLANIFICADOR> <IP_PLACA> <IP_STORAGE>"
}

compilar() {
  azul "==> Compilando"
  for m in utils planificador placa core storage; do
    (cd "$TP/$m" && make) > /tmp/compilar_$m.txt 2>&1 \
      && verde "   $m OK" \
      || { rojo "   $m FALLÓ (ver /tmp/compilar_$m.txt)"; tail -20 /tmp/compilar_$m.txt; exit 1; }
  done
}

# ---------------------------------------------------------------------------
aplicar_ips() {
  local IP_PLANIF=$1 IP_PLACA=$2 IP_STORAGE=$3
  if [ -z "$IP_STORAGE" ]; then rojo "Faltan IPs. Uso: ./entrenados.sh ips <IP_PLANIF> <IP_PLACA> <IP_STORAGE>"; exit 1; fi
  [ -d "$EF" ] || { rojo "No están las pruebas: corré primero ./entrenados.sh instalar"; exit 1; }
  echo "$IP_PLANIF $IP_PLACA $IP_STORAGE" > "$ARCH_IPS"
  find "$EF/escenarios" -name '*.config' -exec sed -i \
    -e "s/^IP_PLANIFICADOR=.*/IP_PLANIFICADOR=$IP_PLANIF/" \
    -e "s/^IP_PLACA=.*/IP_PLACA=$IP_PLACA/" \
    -e "s/^IP_STORAGE=.*/IP_STORAGE=$IP_STORAGE/" {} +
  verde "IPs aplicadas a todas las configs de las pruebas:"
  echo "   Planificador=$IP_PLANIF  Placa=$IP_PLACA  Storage=$IP_STORAGE"
}

# ---------------------------------------------------------------------------
# Traduce <prueba> [variante] a carpeta de configs, runtime y Job inicial
resolver_prueba() {
  PRUEBA=$1; VAR=$2
  case "$PRUEBA" in
    plani|planificacion)
      ESC=01_planificacion; JOB=PLANIFICACION.asm
      case "$VAR" in fifo) SUB=FIFO; RT=01_planificacion_fifo;; rr) SUB=RR; RT=01_planificacion_rr;;
                     hrrn) SUB=HRRN; RT=01_planificacion_hrrn;; *) rojo "Variante: fifo | rr | hrrn"; exit 1;; esac;;
    memoria|mem)
      ESC=02_memoria; JOB=MEMORIA.asm
      case "$VAR" in lru) SUB=LRU; RT=02_memoria_lru;; clockm|clock-m|clock) SUB=CLOCK-M; RT=02_memoria_clockm;;
                     *) rojo "Variante: lru | clockm"; exit 1;; esac;;
    servicios|serv)
      ESC=03_servicios; JOB=SERVICIOS.asm; SUB=""; RT=03_servicios;;
    storage|st)
      ESC=04_storage
      case "$VAR" in checkpoints|ck|1) SUB=checkpoints; RT=04_storage_checkpoints; JOB=ST_ENTRENAR.asm;;
                     fslleno|fs_lleno|fs|2) SUB=fs_lleno; RT=04_storage_fs_lleno; JOB=FS_A.asm;;
                     *) rojo "Variante: checkpoints | fslleno"; exit 1;; esac;;
    journal|jr)
      ESC=05_journal
      case "$VAR" in a|A) SUB=A; RT=05_journal_a; JOB=JOURNAL.asm; JOBV=JOURNAL_VERIFICAR_A.asm;;
                     b|B) SUB=B; RT=05_journal_b; JOB=JOURNAL.asm; JOBV=JOURNAL_VERIFICAR_B.asm;;
                     *) rojo "Variante: a | b"; exit 1;; esac;;
    estabilidad|est)
      ESC=06_estabilidad; JOB=ESTABILIDAD.asm; SUB=""; RT=06_estabilidad;;
    *) rojo "Prueba desconocida: $PRUEBA"; ayuda; exit 1;;
  esac
  CFG="$EF/escenarios/$ESC/configs"
  [ -n "$SUB" ] && CFG_MOD="$CFG/$SUB" || CFG_MOD="$CFG"
}

# Las pruebas sin variante corren el 3er argumento como "extra"
es_prueba_sin_variante() { case "$1" in servicios|serv|estabilidad|est) return 0;; esac; return 1; }

# Guarda el log anterior de un módulo en logs_anteriores/ para arrancar con uno limpio
rotar_log() {
  local f="$EF/$1"
  if [ -f "$f" ]; then
    mkdir -p "$EF/logs_anteriores"
    mv "$f" "$EF/logs_anteriores/${1%.log}_$(date +%H%M%S).log"
  fi
}

chequear_binario() {
  [ -x "$TP/$1/bin/$1" ] || { rojo "No existe $TP/$1/bin/$1: corré ./entrenados.sh compilar"; exit 1; }
}

lanzar() {
  local MOD=$1; shift
  local PRUEBA=$1 VAR=$2 EXTRA=$3
  if es_prueba_sin_variante "$PRUEBA"; then EXTRA=$2; VAR=""; fi
  if [ "$MOD" = "core" ]; then
    # El Core usa la misma config en todas las variantes: core <prueba> <id>
    EXTRA=$2
    case "$PRUEBA" in plani|planificacion) VAR=fifo;; memoria|mem) VAR=lru;;
                      storage|st) VAR=checkpoints;; journal|jr) VAR=a;; *) VAR="";; esac
  fi
  resolver_prueba "$PRUEBA" "$VAR"
  chequear_binario "$MOD"
  cd "$EF" || exit 1

  case "$MOD" in
    storage)
      if [ "$EXTRA" != "reinicio" ]; then
        rm -rf "./runtime/$RT/storage"
        verde "Storage vacío (se borró runtime/$RT/storage)"
      else
        azul "Reinicio: se conserva el volumen y el journal de runtime/$RT/storage"
      fi
      mkdir -p "./runtime/$RT/storage"
      rotar_log storage.log
      azul ">> Storage | prueba $PRUEBA $VAR | config $CFG_MOD/storage.config"
      echo "   Consola: INFO | LS | CAT <nombre> <bytes> | WRITE <nombre> <hexa> | RM <nombre>"
      exec "$TP/storage/bin/storage" "$CFG_MOD/storage.config";;
    placa)
      mkdir -p "./runtime/$RT"
      rotar_log placa.log
      azul ">> Placa | prueba $PRUEBA $VAR | config $CFG_MOD/placa.config"
      echo "   Consola: INFO | TLS"
      exec "$TP/placa/bin/placa" "$CFG_MOD/placa.config";;
    planificador)
      mkdir -p "./runtime/$RT"
      local J=$JOB
      if [ "$EXTRA" = "verificar" ]; then
        [ -n "$JOBV" ] || { rojo "'verificar' es solo para journal"; exit 1; }
        J=$JOBV
      else
        rm -f "./runtime/$RT/reportes.log"
      fi
      rotar_log planificador.log
      azul ">> Planificador | prueba $PRUEBA $VAR | Job inicial $J"
      echo "   Reportes en: $EF/runtime/$RT/reportes.log"
      exec "$TP/planificador/bin/planificador" "$CFG_MOD/planificador.config" "$J";;
    core)
      local ID=${EXTRA:-1}
      [ -f "$CFG/core-$ID.config" ] || { rojo "No existe core-$ID.config en esta prueba"; exit 1; }
      rotar_log "core_$ID.log"
      azul ">> Core $ID | prueba $PRUEBA $VAR"
      exec "$TP/core/bin/core" "$CFG/core-$ID.config" "$ID";;
  esac
}

# ---------------------------------------------------------------------------
case "$1" in
  instalar)  instalar;;
  compilar)  compilar;;
  actualizar)
    # git pull sin pelearse con las IPs que "ips" dejó en las configs
    azul "==> git pull (pide usuario y token)"
    git -C "$TP" stash -q 2>/dev/null
    git -C "$TP" pull || rojo "Falló el git pull"
    git -C "$TP" stash pop -q 2>/dev/null
    compilar
    [ -f "$ARCH_IPS" ] && aplicar_ips $(cat "$ARCH_IPS");;
  ips)       aplicar_ips "$2" "$3" "$4";;
  storage|placa|planificador|core)
    [ -n "$2" ] || { ayuda; exit 1; }
    lanzar "$@";;
  reportes)
    [ -n "$2" ] || { rojo "Uso: ./entrenados.sh reportes <prueba> [variante]"; exit 1; }
    resolver_prueba "$2" "$3"
    azul "Reportes de $EF/runtime/$RT/reportes.log:"
    cat "$EF/runtime/$RT/reportes.log" 2>/dev/null || echo "(todavía no hay reportes)";;
  log)
    [ -n "$2" ] || { rojo "Uso: ./entrenados.sh log <planificador|placa|storage|core_1|...>"; exit 1; }
    less "$EF/${2%.log}.log";;
  logs)
    echo "Logs de los módulos:   $EF/*.log   (los de corridas anteriores en $EF/logs_anteriores/)"
    echo "Reportes del Logger:   $EF/runtime/<prueba>/reportes.log"
    echo "Volumen y journal:     $EF/runtime/<prueba>/storage/";;
  matar)
    pkill -f "$TP/(storage|placa|planificador|core)/bin/" && verde "Módulos finalizados" || echo "No había módulos corriendo";;
  ""|ayuda|-h|--help) ayuda;;
  *) rojo "Comando desconocido: $1"; ayuda; exit 1;;
esac
