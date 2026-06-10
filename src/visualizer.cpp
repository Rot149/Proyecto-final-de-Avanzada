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

// ── Códigos ANSI ─────────────────────────────────────────────────────────────
#define RESET        "\033[0m"
#define BOLD         "\033[1m"
#define LIMPIAR_PANTALLA "\033[2J\033[H"
#define OCULTAR_CURSOR   "\033[?25l"
#define MOSTRAR_CURSOR   "\033[?25h"
#define BORRAR_LINEA     "\033[K"

// Colores para cada caballo (uno por caballo, índice 0-based)
static const char* COLORES_CABALLO[] = {
    "\033[91m",  // rojo brillante    → Caballo 1
    "\033[92m",  // verde brillante   → Caballo 2
    "\033[93m",  // amarillo          → Caballo 3
    "\033[94m",  // azul brillante    → Caballo 4
    "\033[95m",  // magenta           → Caballo 5
    "\033[96m",  // cyan              → Caballo 6+
    "\033[33m",
    "\033[35m",
};
static const int NUM_COLORES = 8;

// Símbolos de caballos (rotan)
static const char* SIMBOLOS_CABALLO[] = { "🐴", "🏇", "🐎", "🦄", "🐴" };
static const int NUM_SIMBOLOS = 5;

// ── Dibuja una barra de progreso ──────────────────────────────────────────────
static void dibujarBarraCaballo(int idCaballo, int distancia, int meta,
                                int anchoBarra, bool esGanador, int posicion)
{
    // idCaballo es 0-based internamente; mostramos como 1-based
    int idMostrado     = idCaballo + 1;
    const char* color  = COLORES_CABALLO[idCaballo % NUM_COLORES];
    const char* simbolo = SIMBOLOS_CABALLO[idCaballo % NUM_SIMBOLOS];

    int relleno = (meta > 0) ? std::min((distancia * anchoBarra) / meta, anchoBarra) : 0;
    int vacio   = anchoBarra - relleno;

    // Posición en carrera (1º, 2º…) solo si está corriendo
    std::string strPosicion = "";
    if (posicion > 0 && !esGanador) {
        strPosicion = std::to_string(posicion) + "º ";
    }

    // Etiqueta
    std::cout << color << BOLD
              << "Caballo " << idMostrado << " " << RESET
              << "\033[90m" << strPosicion << RESET;

    // Barra
    std::cout << "[" << color;
    for (int i = 0; i < relleno; i++) std::cout << "█";
    std::cout << RESET;
    for (int i = 0; i < vacio;   i++) std::cout << "░";
    std::cout << "] ";

    // Distancia
    std::cout << color << std::setw(3) << distancia << "/" << meta << RESET;

    // Símbolo animado
    std::cout << "  " << simbolo;

    // Ganador
    if (esGanador) {
        std::cout << "  " << BOLD << "\033[93m" << "🏆  ¡GANADOR!" << RESET;
    }

    std::cout << BORRAR_LINEA << "\n";
}

// ── Parser del mensaje STATUS ─────────────────────────────────────────────────
struct EstadoCarrera {
    enum class Fase { ESPERANDO, CORRIENDO, TERMINADO } fase = Fase::ESPERANDO;
    std::map<int, int> distancias;  // idCaballo (0-based) → distancia
    int idGanador = -1;
    int meta      = 100;
};

static EstadoCarrera parsearEstado(const std::string& linea) {
    EstadoCarrera estado;
    std::istringstream iss(linea);
    std::string token;
    iss >> token;  // "STATUS"
    if (token != "STATUS") return estado;

    iss >> token;
    if (token == "WAITING") {
        estado.fase = EstadoCarrera::Fase::ESPERANDO;
    } else if (token == "RUNNING") {
        estado.fase = EstadoCarrera::Fase::CORRIENDO;
        std::string par;
        while (iss >> par) {
            // formato: horse0=42/100
            size_t eq    = par.find('=');
            size_t barra = par.find('/');
            if (eq == std::string::npos || barra == std::string::npos) continue;
            std::string strId   = par.substr(5, eq - 5);
            std::string strDist = par.substr(eq + 1, barra - eq - 1);
            std::string strMeta = par.substr(barra + 1);
            try {
                estado.distancias[std::stoi(strId)] = std::stoi(strDist);
                estado.meta = std::stoi(strMeta);
            } catch (...) {}
        }
    } else if (token == "FINISHED") {
        estado.fase = EstadoCarrera::Fase::TERMINADO;
        std::string w;
        iss >> w;
        size_t eq = w.find('=');
        if (eq != std::string::npos) {
            try { estado.idGanador = std::stoi(w.substr(eq + 1)); } catch (...) {}
        }
    }
    return estado;
}

// ── Recepción de líneas del socket ────────────────────────────────────────────
static std::string recibirLinea(int descriptor, std::string& bufer) {
    char buf[512];
    while (true) {
        size_t pos = bufer.find('\n');
        if (pos != std::string::npos) {
            std::string linea = bufer.substr(0, pos);
            bufer.erase(0, pos + 1);
            return linea;
        }
        int n = recv(descriptor, buf, sizeof(buf) - 1, 0);
        if (n <= 0) return "";
        buf[n] = '\0';
        bufer += buf;
    }
}

// ── Señal Ctrl+C ──────────────────────────────────────────────────────────────
static volatile bool g_salir = false;
static void manejadorSenal(int) { g_salir = true; }

// ── Calcula posiciones relativas (1º más adelante) ────────────────────────────
static std::map<int, int> calcularPosiciones(const std::map<int, int>& distancias) {
    // Ordena por distancia descendente y asigna posición
    std::vector<std::pair<int,int>> ordenado(distancias.begin(), distancias.end());
    std::sort(ordenado.begin(), ordenado.end(),
              [](const auto& a, const auto& b){ return a.second > b.second; });
    std::map<int,int> posiciones;
    for (int i = 0; i < (int)ordenado.size(); i++) {
        posiciones[ordenado[i].first] = i + 1;
    }
    return posiciones;
}

// ── Main ──────────────────────────────────────────────────────────────────────
int main(int argc, char* argv[]) {
    const char* anfitrion = "127.0.0.1";
    int puerto = 8080;

    if (argc >= 2) anfitrion = argv[1];
    if (argc >= 3) {
        try { puerto = std::stoi(argv[2]); }
        catch (...) { std::cerr << "Puerto inválido\n"; return 1; }
    }

    signal(SIGINT, manejadorSenal);

    // ── Conectar ──────────────────────────────────────────────────────────────
    int descriptor = socket(AF_INET, SOCK_STREAM, 0);
    if (descriptor < 0) { std::cerr << "Error creando socket\n"; return 1; }

    struct sockaddr_in direccion{};
    direccion.sin_family = AF_INET;
    direccion.sin_port   = htons(puerto);
    if (inet_pton(AF_INET, anfitrion, &direccion.sin_addr) <= 0) {
        std::cerr << "Host inválido: " << anfitrion << "\n";
        return 1;
    }

    std::cout << "Conectando a " << anfitrion << ":" << puerto << "...\n";
    if (connect(descriptor, (struct sockaddr*)&direccion, sizeof(direccion)) < 0) {
        std::cerr << "No se pudo conectar. ¿Está el servidor corriendo?\n";
        return 1;
    }
    std::cout << "Conectado. Iniciando visualización...\n";
    std::this_thread::sleep_for(std::chrono::milliseconds(400));

    // Timeout de recv: 300ms
    struct timeval tv{ 0, 300000 };
    setsockopt(descriptor, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    // ── Bucle de visualización ────────────────────────────────────────────────
    std::cout << OCULTAR_CURSOR;

    const char* spinner[] = { "⠋","⠙","⠹","⠸","⠼","⠴","⠦","⠧","⠇","⠏" };
    const int LARGO_SPINNER = 10;
    const int ANCHO_BARRA   = 38;

    EstadoCarrera ultimoEstado;
    bool terminado      = false;
    int  cuadro         = 0;
    auto tiempoInicio   = std::chrono::steady_clock::now();

    while (!g_salir) {
        // Pedir estado
        std::string solicitud = "STATUS\n";
        if (send(descriptor, solicitud.c_str(), solicitud.size(), MSG_NOSIGNAL) < 0) break;

        std::string linea;

        // Buffer estático para recibirLinea
        static std::string buferRecepcion;
        linea = recibirLinea(descriptor, buferRecepcion);

        if (linea.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            cuadro++;
            // Redibujar spinner aunque no haya datos
            goto dibujar;
        }

        // Procesar mensajes push (WINNER, RACE_STARTING) y respuestas STATUS
        if (linea.rfind("WINNER", 0) == 0) {
            std::istringstream iss(linea);
            std::string w; int ganId = -1;
            iss >> w >> ganId;
            ultimoEstado.fase      = EstadoCarrera::Fase::TERMINADO;
            ultimoEstado.idGanador = ganId;
            terminado = true;
        } else if (linea.rfind("STATUS", 0) == 0) {
            EstadoCarrera s = parsearEstado(linea);
            if (s.fase == EstadoCarrera::Fase::TERMINADO) terminado = true;
            if (s.fase != EstadoCarrera::Fase::TERMINADO || ultimoEstado.distancias.empty()) {
                ultimoEstado = s;
            } else {
                ultimoEstado.fase      = s.fase;
                ultimoEstado.idGanador = s.idGanador;
            }
        }

        dibujar:
        // ── Dibujar cuadro ────────────────────────────────────────────────────
        std::cout << LIMPIAR_PANTALLA;

        // Cabecera
        std::cout << BOLD << "\033[96m"
                  << "╔════════════════════════════════════════════════════════╗\n"
                  << "║       🏁   CARRERA DE CABALLOS  —  EN VIVO   🏁        ║\n"
                  << "╚════════════════════════════════════════════════════════╝\n"
                  << RESET << "\n";

        // Tiempo transcurrido
        auto transcurrido = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - tiempoInicio).count();
        std::cout << "\033[90m  Tiempo: " << transcurrido << "s" << RESET << "\n\n";

        if (ultimoEstado.fase == EstadoCarrera::Fase::ESPERANDO) {
            // Fase de espera con spinner
            std::cout << "  " << "\033[93m" << spinner[cuadro % LARGO_SPINNER] << RESET
                      << "  Esperando que comience la carrera...\n"
                      << "\033[90m  (El servidor lanza la carrera tras 30s de espera)\033[0m\n";

        } else if (ultimoEstado.fase == EstadoCarrera::Fase::CORRIENDO) {
            std::cout << "  \033[92m●\033[0m " << BOLD << "EN CURSO" << RESET
                      << "   Meta: " << BOLD << ultimoEstado.meta << RESET << " metros\n\n";

            auto posiciones = calcularPosiciones(ultimoEstado.distancias);
            for (auto& [id, dist] : ultimoEstado.distancias) {
                dibujarBarraCaballo(id, dist, ultimoEstado.meta, ANCHO_BARRA, false, posiciones[id]);
            }

        } else if (ultimoEstado.fase == EstadoCarrera::Fase::TERMINADO) {
            std::cout << "  \033[93m■\033[0m " << BOLD << "CARRERA TERMINADA" << RESET << "\n\n";

            for (auto& [id, dist] : ultimoEstado.distancias) {
                bool esGanador = (id == ultimoEstado.idGanador);
                dibujarBarraCaballo(id, dist, ultimoEstado.meta, ANCHO_BARRA, esGanador, 0);
            }

            if (ultimoEstado.distancias.empty() && ultimoEstado.idGanador >= 0) {
                std::cout << "\n  " << BOLD << "\033[93m"
                          << "🏆  Ganador: Caballo " << (ultimoEstado.idGanador + 1)
                          << RESET << "\n";
            }

            // Resultado final destacado
            if (ultimoEstado.idGanador >= 0) {
                std::cout << "\n  " << BOLD << "\033[93m"
                          << "══════════════════════════════════════\n"
                          << "  🏆  ¡Caballo " << (ultimoEstado.idGanador + 1)
                          << " gana la carrera!\n"
                          << "  ══════════════════════════════════════"
                          << RESET << "\n";
            }
        }

        // Pie
        std::cout << "\n\033[90m  [Ctrl+C para salir]   Actualizando cada 200ms...\033[0m\n";
        std::cout.flush();

        cuadro++;

        if (terminado) {
            std::this_thread::sleep_for(std::chrono::seconds(6));
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    std::cout << MOSTRAR_CURSOR << "\n\033[0mVisualizador cerrado.\n";
    close(descriptor);
    return 0;
}
