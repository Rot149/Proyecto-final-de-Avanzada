#include "clientes.h"
#include "carrera.h"
#include <sys/socket.h>
#include <unistd.h>
#include <sstream>
#include <cstring>
#include <iostream>

ClientHandler::ClientHandler(int clientFd, Race* race, int id) : fd(clientFd), race(race), clientId(id) {}

ClientHandler::~ClientHandler() {
    running = false;
    if (recvThread.joinable()) {
        recvThread.join();
    }
    // FIX: solo cerrar si no fue cerrado ya por receiveLoop
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
}

void ClientHandler::start() {
    running = true;
    recvThread = std::thread(&ClientHandler::receiveLoop, this);
}

void ClientHandler::sendMessage(const std::string& msg) {
    std::lock_guard<std::mutex> lock(sendMutex);
    if (fd < 0) return;
    // FIX: verificar resultado de send y marcar como desconectado si falla
    ssize_t sent = send(fd, msg.c_str(), msg.size(), MSG_NOSIGNAL);
    if (sent < 0) {
        running = false;
    }
}

void ClientHandler::receiveLoop() {
    char buffer[1024];
    std::string acumulado;
    while (running) {
        int n = recv(fd, buffer, sizeof(buffer)-1, 0);
        if (n <= 0) {
            running = false;
            race->removeClient(this);
            break;
        }
        buffer[n] = '\0';
        acumulado += buffer;
        size_t pos;
        while ((pos = acumulado.find('\n')) != std::string::npos) {
            std::string msg = acumulado.substr(0, pos);
            acumulado.erase(0, pos+1);
            parseMessage(msg);
        }
    }
    // FIX: cerrar fd aquí y marcarlo como -1 para evitar doble close en el destructor
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
}

void ClientHandler::parseMessage(const std::string& msg) {
    std::istringstream iss(msg);
    std::string comando;
    iss >> comando;
    if (comando == "BET") {
        int horseId, amount;
        if (iss >> horseId >> amount) {
            Bet bet{clientId, horseId, amount};
            race->addBet(bet);
            sendMessage("BET_ACCEPTED\n");
        } else {
            sendMessage("BET_REJECTED Invalid format\n");
        }
    } else if (comando == "STATUS") {
        sendMessage(race->getStatus());
    } else if (comando == "READY") {
        // opcional: podría usarse para sincronizar inicio
    } else if (comando == "QUIT") {
        running = false;
        race->removeClient(this);
    } else {
        sendMessage("UNKNOWN COMMAND\n");
    }
}
