#!/usr/bin/env bash
# =============================================================================
#  simular.sh — Simulación completa de la carrera de caballos
#  Lanza el servidor (5 caballos, meta=100), hace apuestas automáticas
#  y abre el visualizador en la misma terminal.
# =============================================================================

set -e

BIN="./build/bin"
PORT=8080
NUM_CABALLOS=5
META=100

# Colores para mensajes del script
RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'
CYAN='\033[0;36m'; BOLD='\033[1m'; NC='\033[0m'

# ── Verificar que los binarios existen ────────────────────────────────────────
if [ ! -f "$BIN/proyecto_final" ] || [ ! -f "$BIN/visualizer" ]; then
    echo -e "${YELLOW}Compilando el proyecto...${NC}"
    mkdir -p build
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$(pwd)/build/bin" > /dev/null 2>&1
    cmake --build build --parallel > /dev/null 2>&1
    echo -e "${GREEN}✓ Compilación exitosa${NC}"
fi

# ── Verificar que nc (netcat) está disponible ─────────────────────────────────
if ! command -v nc &> /dev/null; then
    echo -e "${RED}Error: 'nc' (netcat) no está instalado.${NC}"
    echo "Instálalo con: sudo apt install netcat-openbsd"
    exit 1
fi

# ── Limpiar procesos anteriores en el mismo puerto ───────────────────────────
echo -e "${CYAN}Limpiando puerto $PORT si estaba en uso...${NC}"
fuser -k ${PORT}/tcp 2>/dev/null || true
sleep 0.5

# ── Función de limpieza al salir ──────────────────────────────────────────────
cleanup() {
    echo -e "\n${YELLOW}Deteniendo simulación...${NC}"
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
    echo -e "${GREEN}Simulación terminada.${NC}"
}
trap cleanup EXIT INT TERM

# ── 1. Lanzar el servidor en background ───────────────────────────────────────
echo -e "\n${BOLD}${CYAN}════════════════════════════════════════${NC}"
echo -e "${BOLD}  🏇  SIMULACIÓN CARRERA DE CABALLOS  🏇${NC}"
echo -e "${BOLD}${CYAN}════════════════════════════════════════${NC}\n"

echo -e "${GREEN}[1/4]${NC} Iniciando servidor  (puerto=$PORT, caballos=$NUM_CABALLOS, meta=$META)..."
"$BIN/proyecto_final" $PORT $NUM_CABALLOS $META &
SERVER_PID=$!
echo -e "      PID del servidor: ${BOLD}$SERVER_PID${NC}"

# Esperar a que el servidor esté listo para aceptar conexiones
echo -e "${GREEN}[2/4]${NC} Esperando que el servidor esté listo..."
for i in $(seq 1 20); do
    if nc -z 127.0.0.1 $PORT 2>/dev/null; then
        echo -e "      ${GREEN}✓ Servidor listo${NC} (${i}00ms)"
        break
    fi
    sleep 0.1
done

# ── 2. Hacer apuestas automáticas ─────────────────────────────────────────────
echo -e "${GREEN}[3/4]${NC} Realizando apuestas automáticas..."

# Función para enviar una apuesta: BET <horseId_0based> <cantidad>
# Los caballos internamente son 0-4, pero el usuario los ve como 1-5
place_bet() {
    local horse_display=$1   # 1-5 (lo que ve el usuario)
    local amount=$2
    local horse_id=$((horse_display - 1))  # convertir a 0-based para el servidor
    local label="Cliente apostando ${amount}€ al Caballo ${horse_display}"

    echo -e "      💰 ${label}"
    # Enviar apuesta y cerrar conexión inmediatamente (-w 1 = timeout 1s)
    printf "BET %d %d\nQUIT\n" "$horse_id" "$amount" | nc -w 1 127.0.0.1 $PORT > /dev/null 2>&1 || true
    sleep 0.3
}

# 5 apuestas a distintos caballos
place_bet 1 150    # 150€ al Caballo 1
place_bet 3 200    # 200€ al Caballo 3
place_bet 5 100    # 100€ al Caballo 5
place_bet 2 175    # 175€ al Caballo 2
place_bet 4 125    # 125€ al Caballo 4

echo -e "      ${GREEN}✓ Apuestas registradas${NC}"
echo -e "      Total apostado: ${BOLD}750€${NC}\n"

# ── 3. Mostrar tabla de apuestas ──────────────────────────────────────────────
echo -e "  ┌─────────────────────────────────────┐"
echo -e "  │         APUESTAS REGISTRADAS        │"
echo -e "  ├──────────────┬──────────────────────┤"
echo -e "  │  Caballo 1   │  150 €               │"
echo -e "  │  Caballo 2   │  175 €               │"
echo -e "  │  Caballo 3   │  200 €               │"
echo -e "  │  Caballo 4   │  125 €               │"
echo -e "  │  Caballo 5   │  100 €               │"
echo -e "  ├──────────────┴──────────────────────┤"
echo -e "  │  TOTAL       │  750 €               │"
echo -e "  └─────────────────────────────────────┘\n"

# ── 4. Lanzar el visualizador (ocupa la terminal) ─────────────────────────────
echo -e "${GREEN}[4/4]${NC} Iniciando visualizador... ${YELLOW}(Ctrl+C para salir)${NC}\n"
sleep 1

"$BIN/visualizer" 127.0.0.1 $PORT

# cleanup se ejecuta automáticamente al salir (trap)
