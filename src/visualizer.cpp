// visualizer.cpp — Cliente de visualización en terminal para la carrera de caballos
// Uso: ./visualizer [host] [puerto]
// Conecta al servidor y pinta en tiempo real el progreso de cada caballo.
// Los caballos se muestran como Caballo 1..N (el servidor usa IDs 0-based internamente).

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <thread>
#include <cstring>
#include <algorithm>
#include <csignal>
#include <iomanip>

// ── ANSI escape codes ────────────────────────────────────────────────────────
#define RESET        "\033[0m"
#define BOLD         "\033[1m"
#define CLEAR_SCREEN "\033[2J\033[H"
#define HIDE_CURSOR  "\033[?25l"
#define SHOW_CURSOR  "\033[?25h"
#define ERASE_LINE   "\033[K"

// Colores para cada caballo (uno por caballo, índice 0-based)
static const char* HORSE_COLORS[] = {
    "\033[91m",  // rojo brillante    → Caballo 1
    "\033[92m",  // verde brillante   → Caballo 2
    "\033[93m",  // amarillo          → Caballo 3
    "\033[94m",  // azul brillante    → Caballo 4
    "\033[95m",  // magenta           → Caballo 5
    "\033[96m",  // cyan              → Caballo 6+
    "\033[33m",
    "\033[35m",
};
static const int NUM_COLORS = 8;

// Símbolos de caballos (rotan)
static const char* HORSE_SYMBOLS[] = { "🐴", "🏇", "🐎", "🦄", "🐴" };
static const int NUM_SYMBOLS = 5;

// ── Dibuja una barra de progreso ──────────────────────────────────────────────
static void drawHorseBar(int horseId, int distance, int meta,
                         int barWidth, bool isWinner, int position)
{
    // horseId es 0-based internamente; mostramos como 1-based
    int displayId      = horseId + 1;
    const char* color  = HORSE_COLORS[horseId % NUM_COLORS];
    const char* symbol = HORSE_SYMBOLS[horseId % NUM_SYMBOLS];

    int filled = (meta > 0) ? std::min((distance * barWidth) / meta, barWidth) : 0;
    int empty  = barWidth - filled;

    // Posición en carrera (1º, 2º…) solo si está corriendo
    std::string posStr = "";
    if (position > 0 && !isWinner) {
        posStr = std::to_string(position) + "º ";
    }

    // Etiqueta
    std::cout << color << BOLD
              << "Caballo " << displayId << " " << RESET
              << "\033[90m" << posStr << RESET;

    // Barra
    std::cout << "[" << color;
    for (int i = 0; i < filled; i++) std::cout << "█";
    std::cout << RESET;
    for (int i = 0; i < empty;  i++) std::cout << "░";
    std::cout << "] ";

    // Distancia
    std::cout << color << std::setw(3) << distance << "/" << meta << RESET;

    // Símbolo animado
    std::cout << "  " << symbol;

    // Ganador
    if (isWinner) {
        std::cout << "  " << BOLD << "\033[93m" << "🏆  ¡GANADOR!" << RESET;
    }

    std::cout << ERASE_LINE << "\n";
}

// ── Parser del mensaje STATUS ─────────────────────────────────────────────────
struct RaceState {
    enum class Phase { WAITING, RUNNING, FINISHED } phase = Phase::WAITING;
    std::map<int, int> distances;  // horseId (0-based) → distancia
    int winnerId = -1;
    int meta     = 100;
};

static RaceState parseStatus(const std::string& line) {
    RaceState state;
    std::istringstream iss(line);
    std::string token;
    iss >> token;  // "STATUS"
    if (token != "STATUS") return state;

    iss >> token;
    if (token == "WAITING") {
        state.phase = RaceState::Phase::WAITING;
    } else if (token == "RUNNING") {
        state.phase = RaceState::Phase::RUNNING;
        std::string pair;
        while (iss >> pair) {
            // formato: horse0=42/100
            size_t eq    = pair.find('=');
            size_t slash = pair.find('/');
            if (eq == std::string::npos || slash == std::string::npos) continue;
            std::string idStr   = pair.substr(5, eq - 5);
            std::string distStr = pair.substr(eq + 1, slash - eq - 1);
            std::string metaStr = pair.substr(slash + 1);
            try {
                state.distances[std::stoi(idStr)] = std::stoi(distStr);
                state.meta = std::stoi(metaStr);
            } catch (...) {}
        }
    } else if (token == "FINISHED") {
        state.phase = RaceState::Phase::FINISHED;
        std::string w;
        iss >> w;
        size_t eq = w.find('=');
        if (eq != std::string::npos) {
            try { state.winnerId = std::stoi(w.substr(eq + 1)); } catch (...) {}
        }
    }
    return state;
}

// ── Recepción de líneas del socket ────────────────────────────────────────────
static std::string recvLine(int fd, std::string& buffer) {
    char buf[512];
    while (true) {
        size_t pos = buffer.find('\n');
        if (pos != std::string::npos) {
            std::string line = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);
            return line;
        }
        int n = recv(fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0) return "";
        buf[n] = '\0';
        buffer += buf;
    }
}

// ── Señal Ctrl+C ──────────────────────────────────────────────────────────────
static volatile bool g_quit = false;
static void sigHandler(int) { g_quit = true; }

// ── Calcula posiciones relativas (1º más adelante) ────────────────────────────
static std::map<int, int> calcPositions(const std::map<int, int>& distances) {
    // Ordena por distancia descendente y asigna posición
    std::vector<std::pair<int,int>> sorted(distances.begin(), distances.end());
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b){ return a.second > b.second; });
    std::map<int,int> pos;
    for (int i = 0; i < (int)sorted.size(); i++) {
        pos[sorted[i].first] = i + 1;
    }
    return pos;
}

// ── Main ──────────────────────────────────────────────────────────────────────
int main(int argc, char* argv[]) {
    const char* host = "127.0.0.1";
    int port = 8080;

    if (argc >= 2) host = argv[1];
    if (argc >= 3) {
        try { port = std::stoi(argv[2]); }
        catch (...) { std::cerr << "Puerto inválido\n"; return 1; }
    }

    signal(SIGINT, sigHandler);

    // ── Conectar ──────────────────────────────────────────────────────────────
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { std::cerr << "Error creando socket\n"; return 1; }

    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) <= 0) {
        std::cerr << "Host inválido: " << host << "\n";
        return 1;
    }

    std::cout << "Conectando a " << host << ":" << port << "...\n";
    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "No se pudo conectar. ¿Está el servidor corriendo?\n";
        return 1;
    }
    std::cout << "Conectado. Iniciando visualización...\n";
    std::this_thread::sleep_for(std::chrono::milliseconds(400));

    // Timeout de recv: 300ms
    struct timeval tv{ 0, 300000 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    // ── Bucle de visualización ────────────────────────────────────────────────
    std::cout << HIDE_CURSOR;

    const char* spinner[] = { "⠋","⠙","⠹","⠸","⠼","⠴","⠦","⠧","⠇","⠏" };
    const int SPINNER_LEN = 10;
    const int BAR_WIDTH   = 38;

    RaceState lastState;
    bool finished  = false;
    int  frame     = 0;
    auto startTime = std::chrono::steady_clock::now();

    while (!g_quit) {
        // Pedir estado
        std::string req = "STATUS\n";
        if (send(fd, req.c_str(), req.size(), MSG_NOSIGNAL) < 0) break;

        std::string line;

        // Usamos un buffer estático para recvLine
        static std::string recvBuf;
        line = recvLine(fd, recvBuf);

        if (line.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            frame++;
            // Redibujar spinner aunque no haya datos
            goto draw;
        }

        // Procesar mensajes push (WINNER, RACE_STARTING) y respuestas STATUS
        if (line.rfind("WINNER", 0) == 0) {
            std::istringstream iss(line);
            std::string w; int wid = -1;
            iss >> w >> wid;
            lastState.phase    = RaceState::Phase::FINISHED;
            lastState.winnerId = wid;
            finished = true;
        } else if (line.rfind("STATUS", 0) == 0) {
            RaceState s = parseStatus(line);
            if (s.phase == RaceState::Phase::FINISHED) finished = true;
            if (s.phase != RaceState::Phase::FINISHED || lastState.distances.empty()) {
                lastState = s;
            } else {
                lastState.phase    = s.phase;
                lastState.winnerId = s.winnerId;
            }
        }

        draw:
        // ── Dibujar frame ─────────────────────────────────────────────────────
        std::cout << CLEAR_SCREEN;

        // Cabecera
        std::cout << BOLD << "\033[96m"
                  << "╔════════════════════════════════════════════════════════╗\n"
                  << "║       🏁   CARRERA DE CABALLOS  —  EN VIVO   🏁        ║\n"
                  << "╚════════════════════════════════════════════════════════╝\n"
                  << RESET << "\n";

        // Tiempo transcurrido
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - startTime).count();
        std::cout << "\033[90m  Tiempo: " << elapsed << "s" << RESET << "\n\n";

        if (lastState.phase == RaceState::Phase::WAITING) {
            // Fase de espera con spinner
            std::cout << "  " << "\033[93m" << spinner[frame % SPINNER_LEN] << RESET
                      << "  Esperando que comience la carrera...\n"
                      << "\033[90m  (El servidor lanza la carrera tras 30s de espera)\033[0m\n";

        } else if (lastState.phase == RaceState::Phase::RUNNING) {
            std::cout << "  \033[92m●\033[0m " << BOLD << "EN CURSO" << RESET
                      << "   Meta: " << BOLD << lastState.meta << RESET << " metros\n\n";

            auto positions = calcPositions(lastState.distances);
            for (auto& [id, dist] : lastState.distances) {
                drawHorseBar(id, dist, lastState.meta, BAR_WIDTH, false, positions[id]);
            }

        } else if (lastState.phase == RaceState::Phase::FINISHED) {
            std::cout << "  \033[93m■\033[0m " << BOLD << "CARRERA TERMINADA" << RESET << "\n\n";

            for (auto& [id, dist] : lastState.distances) {
                bool isWinner = (id == lastState.winnerId);
                drawHorseBar(id, dist, lastState.meta, BAR_WIDTH, isWinner, 0);
            }

            if (lastState.distances.empty() && lastState.winnerId >= 0) {
                std::cout << "\n  " << BOLD << "\033[93m"
                          << "🏆  Ganador: Caballo " << (lastState.winnerId + 1)
                          << RESET << "\n";
            }

            // Resultado final destacado
            if (lastState.winnerId >= 0) {
                std::cout << "\n  " << BOLD << "\033[93m"
                          << "══════════════════════════════════════\n"
                          << "  🏆  ¡Caballo " << (lastState.winnerId + 1)
                          << " gana la carrera!\n"
                          << "  ══════════════════════════════════════"
                          << RESET << "\n";
            }
        }

        // Pie
        std::cout << "\n\033[90m  [Ctrl+C para salir]   Actualizando cada 200ms...\033[0m\n";
        std::cout.flush();

        frame++;

        if (finished) {
            std::this_thread::sleep_for(std::chrono::seconds(6));
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    std::cout << SHOW_CURSOR << "\n\033[0mVisualizador cerrado.\n";
    close(fd);
    return 0;
}
