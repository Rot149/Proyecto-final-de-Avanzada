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
    ClientHandler(int clientFd, Race* race, int id);
    ~ClientHandler();

    void start();
    void sendMessage(const std::string& msg);

private:
    void receiveLoop();
    void parseMessage(const std::string& msg);

    int fd;
    Race* race;
    int clientId;
    std::atomic<bool> running{false};
    std::thread recvThread;
    std::mutex sendMutex;
};

#endif // CLIENTES_H
