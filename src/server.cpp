// Server.cpp
#include "server.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <iostream>
#include <chrono>
#include <thread>

Server::Server(int port, int numCaballos, int meta)
    : port(port), numCaballos(numCaballos), meta(meta),
      race(std::make_unique<Race>(numCaballos, meta)), serverFd(-1)
{
    serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0) {
        std::cerr << "Error creando socket\n";
        exit(1);
    }
    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in address{};
    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port        = htons(port);

    if (bind(serverFd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        std::cerr << "Error en bind\n";
        exit(1);
    }
    if (listen(serverFd, 10) < 0) {
        std::cerr << "Error en listen\n";
        exit(1);
    }
}

Server::~Server() {
    stop();
}

void Server::start() {
    running = true;
    acceptThread = std::thread(&Server::acceptClients, this);

    std::cout << "Esperando clientes durante 30 segundos...\n";
    std::this_thread::sleep_for(std::chrono::seconds(30));

    startRaceWhenReady();

    // Esperar a que todos los caballos terminen
    for (auto& h : horses) {
        h->join();
    }

    stop();
}

void Server::stop() {
    running = false;
    // FIX: cerrar serverFd para desbloquear accept() en acceptClients()
    if (serverFd >= 0) {
        close(serverFd);
        serverFd = -1;
    }
    if (acceptThread.joinable()) {
        acceptThread.join();
    }
}

void Server::acceptClients() {
    int nextId = 0;
    while (running) {
        struct sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(serverFd, (struct sockaddr*)&clientAddr, &clientLen);
        if (clientFd < 0) {
            if (!running) break;   // cierre normal
            continue;
        }
        std::cout << "Cliente " << nextId << " conectado\n";
        auto handler = std::make_unique<ClientHandler>(clientFd, race.get(), nextId++);
        race->registerClient(handler.get());
        handler->start();
        handlers.push_back(std::move(handler));
    }
}

void Server::startRaceWhenReady() {
    // FIX: crear y lanzar los caballos antes de notificar el inicio
    std::cout << "Lanzando carrera con " << numCaballos << " caballos, meta=" << meta << "\n";
    for (int i = 0; i < numCaballos; i++) {
        auto h = std::make_unique<Horse>(i, race.get(), meta);
        h->start();
        horses.push_back(std::move(h));
    }
    race->startRace();
}
