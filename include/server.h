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
    Server(int port, int numCaballos, int meta);
    ~Server();

    void start();
    void stop();

private:
    void acceptClients();
    void startRaceWhenReady();

    int serverFd;
    int port;
    int numCaballos;
    int meta;
    std::unique_ptr<Race> race;
    std::atomic<bool> running{false};
    std::vector<std::unique_ptr<ClientHandler>> handlers;
    std::vector<std::unique_ptr<Horse>> horses;
    std::thread acceptThread;
};
#endif // SERVER_H
