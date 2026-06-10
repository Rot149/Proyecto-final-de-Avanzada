#include "clientes.h"
#include "carrera.h"
#include <sys/socket.h>
#include <unistd.h>
#include <sstream>
#include <cstring>
#include <iostream>

ClientHandler::ClientHandler(int descriptorCliente, Race* carrera, int id)
    : descriptor(descriptorCliente), carrera(carrera), idCliente(id) {}

ClientHandler::~ClientHandler() {
    corriendo = false;
    if (hiloRecepcion.joinable()) {
        hiloRecepcion.join();
    }
    // Solo cerrar si no fue cerrado ya por receiveLoop
    if (descriptor >= 0) {
        close(descriptor);
        descriptor = -1;
    }
}

void ClientHandler::start() {
    corriendo = true;
    hiloRecepcion = std::thread(&ClientHandler::receiveLoop, this);
}

void ClientHandler::sendMessage(const std::string& mensaje) {
    std::lock_guard<std::mutex> bloqueo(mutexEnvio);
    if (descriptor < 0) return;
    // Verificar resultado de send y marcar como desconectado si falla
    ssize_t enviado = send(descriptor, mensaje.c_str(), mensaje.size(), MSG_NOSIGNAL);
    if (enviado < 0) {
        corriendo = false;
    }
}

void ClientHandler::receiveLoop() {
    char bufer[1024];
    std::string acumulado;
    while (corriendo) {
        int n = recv(descriptor, bufer, sizeof(bufer)-1, 0);
        if (n <= 0) {
            corriendo = false;
            carrera->removeClient(this);
            break;
        }
        bufer[n] = '\0';
        acumulado += bufer;
        size_t pos;
        while ((pos = acumulado.find('\n')) != std::string::npos) {
            std::string mensaje = acumulado.substr(0, pos);
            acumulado.erase(0, pos+1);
            parseMessage(mensaje);
        }
    }
    // Cerrar descriptor aquí y marcarlo como -1 para evitar doble close en el destructor
    if (descriptor >= 0) {
        close(descriptor);
        descriptor = -1;
    }
}

void ClientHandler::parseMessage(const std::string& mensaje) {
    std::istringstream iss(mensaje);
    std::string comando;
    iss >> comando;
    if (comando == "BET") {
        int idCaballo, monto;
        if (iss >> idCaballo >> monto) {
            Bet apuesta{idCliente, idCaballo, monto};
            carrera->addBet(apuesta);
            sendMessage("BET_ACCEPTED\n");
        } else {
            sendMessage("BET_REJECTED Invalid format\n");
        }
    } else if (comando == "STATUS") {
        sendMessage(carrera->getStatus());
    } else if (comando == "BETS") {
        sendMessage(carrera->getBets());
    } else if (comando == "READY") {
        // opcional: podría usarse para sincronizar inicio
    } else if (comando == "QUIT") {
        corriendo = false;
        carrera->removeClient(this);
    } else {
        sendMessage("UNKNOWN COMMAND\n");
    }
}
