// Race.h
#ifndef CARRERA_H
#define CARRERA_H
#include <vector>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <memory>
#include <string>
#include "apuesta.h"



class ClientHandler;  // forward declaration (suficiente para el .h)

class Race {
public:
    Race(int numCaballos, int meta);
    ~Race();

    void waitForStart();
    void updateDistance(int horseId, int increment);
    int getDistance(int horseId);
    bool hasWinner() const;
    void declareWinner(int horseId);

    void startRace();
    void addBet(const Bet& bet);
    void registerClient(ClientHandler* client);
    void removeClient(ClientHandler* client);
    void broadcast(const std::string& msg);

    int getWinnerId() const;
    int calculatePayout(const Bet& bet) const;
    std::string getStatus();

private:
    int numCaballos;
    int meta;
    std::vector<int> distancias;
    mutable std::mutex mtxDistancias;

    std::atomic<bool> ganador{false};
    std::atomic<int> winnerId{-1};
    std::mutex mtxWinner;

    std::atomic<bool> carreraIniciada{false};
    std::mutex mtxInicio;
    std::condition_variable cvInicio;

    std::vector<Bet> apuestas;
    mutable std::mutex mtxApuestas;
    int totalApostado = 0;

    std::vector<ClientHandler*> clientes;
    std::mutex mtxClientes;
};

#endif // CARRERA_H

