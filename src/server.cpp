// Server.cpp
#include "server.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <iostream>
#include <chrono>
#include <thread>

Server::Server(int puerto, int numCaballos, int meta)
    : puerto(puerto), numCaballos(numCaballos), meta(meta),
      carrera(std::make_unique<Race>(numCaballos, meta)), descriptorServidor(-1)
{
    descriptorServidor = socket(AF_INET, SOCK_STREAM, 0);
    if (descriptorServidor < 0) {
        std::cerr << "Error creando socket\n";
        exit(1);
    }
    int opcion = 1;
    setsockopt(descriptorServidor, SOL_SOCKET, SO_REUSEADDR, &opcion, sizeof(opcion));

    struct sockaddr_in direccion{};
    direccion.sin_family      = AF_INET;
    direccion.sin_addr.s_addr = INADDR_ANY;
    direccion.sin_port        = htons(puerto);

    if (bind(descriptorServidor, (struct sockaddr*)&direccion, sizeof(direccion)) < 0) {
        std::cerr << "Error en bind\n";
        exit(1);
    }
    if (listen(descriptorServidor, 10) < 0) {
        std::cerr << "Error en listen\n";
        exit(1);
    }
}

Server::~Server() {
    stop();
}

void Server::start() {
    corriendo = true;
    hiloAceptar = std::thread(&Server::acceptClients, this);

    std::cout << "Esperando clientes...\n";
    std::cout <<" ------- Presiona ENTER para iniciar la carrera.-------\n";
    std::cin.get();

    startRaceWhenReady();

    // Esperar a que todos los caballos terminen
    for (auto& caballo : caballos) {
        caballo->join();
    }

    std::cout << "Carrera terminada. Cerrando servidor...\n";

    // Dar tiempo a los clientes para recibir el mensaje WINNER antes de cerrar
    std::this_thread::sleep_for(std::chrono::seconds(5));

    // Cerrar todos los clientes conectados
    manejadores.clear();

    stop();
}

void Server::stop() {
    corriendo = false;
    // Cerrar descriptorServidor para desbloquear accept() en acceptClients()
    if (descriptorServidor >= 0) {
        close(descriptorServidor);
        descriptorServidor = -1;
    }
    if (hiloAceptar.joinable()) {
        hiloAceptar.join();
    }
    std::cout << "Servidor cerrado.\n";
}

void Server::acceptClients() {
    int siguienteId = 0;
    while (corriendo) {
        struct sockaddr_in dirCliente{};
        socklen_t longCliente = sizeof(dirCliente);
        int descriptorCliente = accept(descriptorServidor, (struct sockaddr*)&dirCliente, &longCliente);
        if (descriptorCliente < 0) {
            if (!corriendo) break;   // cierre normal
            continue;
        }
        std::cout << "Cliente " << siguienteId << " conectado\n";
        auto manejador = std::make_unique<ClientHandler>(descriptorCliente, carrera.get(), siguienteId++);
        carrera->registerClient(manejador.get());
        manejador->start();
        manejadores.push_back(std::move(manejador));
    }
}

void Server::startRaceWhenReady() {
    // Crear y lanzar los caballos antes de notificar el inicio
    std::cout << "Lanzando carrera con " << numCaballos << " caballos, meta=" << meta << "\n";
    for (int i = 0; i < numCaballos; i++) {
        auto caballo = std::make_unique<Horse>(i, carrera.get(), meta);
        caballo->start();
        caballos.push_back(std::move(caballo));
    }
    carrera->startRace();
}
