// Carrera.cpp
#include "carrera.h"
#include "clientes.h"
#include <algorithm>
#include <sstream>

Race::Race(int numCaballos, int meta) : numCaballos(numCaballos), meta(meta), distancias(numCaballos, 0) {}

Race::~Race() = default;

void Race::waitForStart() {
    std::unique_lock<std::mutex> bloqueo(mtxInicio);
    cvInicio.wait(bloqueo, [this]{ return carreraIniciada.load(); });
}

void Race::updateDistance(int idCaballo, int incremento) {
    std::lock_guard<std::mutex> bloqueo(mtxDistancias);
    if (idCaballo >= 0 && idCaballo < numCaballos) {
        distancias[idCaballo] += incremento;
    }
}

int Race::getDistance(int idCaballo) {
    std::lock_guard<std::mutex> bloqueo(mtxDistancias);
    if (idCaballo >= 0 && idCaballo < numCaballos) {
        return distancias[idCaballo];
    }
    return 0;
}

bool Race::hasWinner() const {
    return ganador.load();
}

void Race::declareWinner(int idCaballo) {
    // Construir el mensaje dentro del lock, pero hacer broadcast fuera
    // para evitar deadlock entre mtxGanador y mtxClientes
    std::string mensaje;
    {
        std::lock_guard<std::mutex> bloqueo(mtxGanador);
        if (!ganador) {
            ganador = true;
            idGanador = idCaballo;
            std::ostringstream oss;
            oss << "WINNER " << idCaballo << "\n";
            mensaje = oss.str();
        }
    }
    if (!mensaje.empty()) {
        broadcast(mensaje);
    }
}

void Race::startRace() {
    {
        std::lock_guard<std::mutex> bloqueo(mtxInicio);
        carreraIniciada = true;
    }
    cvInicio.notify_all();
    broadcast("RACE_STARTING\n");
}

void Race::addBet(const Bet& apuesta) {
    std::lock_guard<std::mutex> bloqueo(mtxApuestas);
    apuestas.push_back(apuesta);
    totalApostado += apuesta.monto;
}

int Race::getWinnerId() const {
    return idGanador.load();
}

int Race::calculatePayout(const Bet& apuesta) const {
    // Proteger apuestas con su mutex (declarado mutable en el .h)
    std::lock_guard<std::mutex> bloqueo(mtxApuestas);
    int ganadores = std::count_if(apuestas.begin(), apuestas.end(),
        [&](const Bet& b){ return b.idCaballo == idGanador.load(); });
    if (ganadores == 0) return 0;
    return totalApostado / ganadores;
}

std::string Race::getStatus() {
    // Leer carreraIniciada (atomic) y distancias bajo su propio mutex
    std::lock_guard<std::mutex> bloqueo(mtxDistancias);
    std::ostringstream oss;
    if (ganador.load()) {
        oss << "STATUS FINISHED winner=" << idGanador.load() << "\n";
    } else if (carreraIniciada.load()) {
        oss << "STATUS RUNNING ";
        for (int i = 0; i < numCaballos; i++) {
            oss << "horse" << i << "=" << distancias[i] << "/" << meta;
            if (i < numCaballos - 1) oss << " ";
        }
        oss << "\n";
    } else {
        oss << "STATUS WAITING\n";
    }
    return oss.str();
}

void Race::registerClient(ClientHandler* cliente) {
    std::lock_guard<std::mutex> bloqueo(mtxClientes);
    clientes.push_back(cliente);
}

void Race::removeClient(ClientHandler* cliente) {
    std::lock_guard<std::mutex> bloqueo(mtxClientes);
    clientes.erase(std::remove(clientes.begin(), clientes.end(), cliente), clientes.end());
}

std::string Race::getBets() {
    std::lock_guard<std::mutex> bloqueo(mtxApuestas);
    std::ostringstream oss;
    if (apuestas.empty()) {
        oss << "BETS_EMPTY\n";
    } else {
        for (const auto& a : apuestas) {
            oss << "BETS cliente=" << a.idCliente
                << " caballo=" << (a.idCaballo + 1)
                << " monto=" << a.monto << "\n";
        }
        oss << "BETS_TOTAL " << totalApostado << "\n";
    }
    return oss.str();
}

void Race::broadcast(const std::string& mensaje) {
    std::lock_guard<std::mutex> bloqueo(mtxClientes);
    for (auto* cliente : clientes) {
        cliente->sendMessage(mensaje);
    }
}
