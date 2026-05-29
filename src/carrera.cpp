// Race.cpp
#include "carrera.h"
#include "clientes.h"
#include <algorithm>
#include <sstream>

Race::Race(int numCaballos, int meta) : numCaballos(numCaballos), meta(meta), distancias(numCaballos, 0) {}

Race::~Race() = default;

void Race::waitForStart() {
    std::unique_lock<std::mutex> lock(mtxInicio);
    cvInicio.wait(lock, [this]{ return carreraIniciada.load(); });
}

void Race::updateDistance(int horseId, int increment) {
    std::lock_guard<std::mutex> lock(mtxDistancias);
    if (horseId >= 0 && horseId < numCaballos) {
        distancias[horseId] += increment;
    }
}

int Race::getDistance(int horseId) {
    std::lock_guard<std::mutex> lock(mtxDistancias);
    if (horseId >= 0 && horseId < numCaballos) {
        return distancias[horseId];
    }
    return 0;
}

bool Race::hasWinner() const {
    return ganador.load();
}

void Race::declareWinner(int horseId) {
    // FIX: construir el mensaje dentro del lock, pero hacer broadcast fuera
    // para evitar deadlock entre mtxWinner y mtxClientes
    std::string msg;
    {
        std::lock_guard<std::mutex> lock(mtxWinner);
        if (!ganador) {
            ganador = true;
            winnerId = horseId;
            std::ostringstream oss;
            oss << "WINNER " << horseId << "\n";
            msg = oss.str();
        }
    }
    if (!msg.empty()) {
        broadcast(msg);
    }
}

void Race::startRace() {
    {
        std::lock_guard<std::mutex> lock(mtxInicio);
        carreraIniciada = true;
    }
    cvInicio.notify_all();
    broadcast("RACE_STARTING\n");
}

void Race::addBet(const Bet& bet) {
    std::lock_guard<std::mutex> lock(mtxApuestas);
    apuestas.push_back(bet);
    totalApostado += bet.amount;
}

int Race::getWinnerId() const {
    return winnerId.load();
}

int Race::calculatePayout(const Bet& bet) const {
    // FIX: proteger apuestas con su mutex (declarado mutable en el .h)
    std::lock_guard<std::mutex> lock(mtxApuestas);
    int ganadores = std::count_if(apuestas.begin(), apuestas.end(),
        [&](const Bet& b){ return b.horseId == winnerId.load(); });
    if (ganadores == 0) return 0;
    return totalApostado / ganadores;
}

std::string Race::getStatus() {
    // FIX: leer carreraIniciada (ahora atomic) y distancias bajo su propio mutex
    std::lock_guard<std::mutex> lock(mtxDistancias);
    std::ostringstream oss;
    if (ganador.load()) {
        oss << "STATUS FINISHED winner=" << winnerId.load() << "\n";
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

void Race::registerClient(ClientHandler* client) {
    std::lock_guard<std::mutex> lock(mtxClientes);
    clientes.push_back(client);
}

void Race::removeClient(ClientHandler* client) {
    std::lock_guard<std::mutex> lock(mtxClientes);
    clientes.erase(std::remove(clientes.begin(), clientes.end(), client), clientes.end());
}

void Race::broadcast(const std::string& msg) {
    std::lock_guard<std::mutex> lock(mtxClientes);
    for (auto* cliente : clientes) {
        cliente->sendMessage(msg);
    }
}
