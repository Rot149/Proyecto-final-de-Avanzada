// clientes.h
#ifndef CLIENTES_H
#define CLIENTES_H
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include "apuesta.h"

class Race;

class ClientHandler {
public:
    ClientHandler(int descriptorCliente, Race* carrera, int id);
    ~ClientHandler();

    void start();
    void sendMessage(const std::string& mensaje);

private:
    void receiveLoop();
    void parseMessage(const std::string& mensaje);

    int descriptor;
    Race* carrera;
    int idCliente;
    std::atomic<bool> corriendo{false};
    std::thread hiloRecepcion;
    std::mutex mutexEnvio;
};

#endif // CLIENTES_H
