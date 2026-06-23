// server.h
#ifndef SERVER_H
#define SERVER_H
#include <vector>
#include <memory>
#include <thread>
#include <atomic>
#include <string>
#include "carrera.h"
#include "clientes.h"
#include "caballo.h"

class Server {
public:
    Server(int puerto, int numCaballos, int meta);
    ~Server();

    void start();
    void stop();

private:
    void acceptClients();
    void startRaceWhenReady();

    int descriptorServidor;
    int puerto;
    int numCaballos;
    int meta;
    std::unique_ptr<Race> carrera;
    std::atomic<bool> corriendo{false};
    std::vector<std::unique_ptr<ClientHandler>> manejadores;
    std::vector<std::unique_ptr<Horse>> caballos;
    std::thread hiloAceptar;
};
#endif // SERVER_H
