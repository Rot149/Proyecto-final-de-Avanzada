// Carrera.h
#ifndef CARRERA_H
#define CARRERA_H
#include <vector>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <memory>
#include <string>
#include "apuesta.h"

class ClientHandler;  // declaración adelantada

class Race {
public:
    Race(int numCaballos, int meta);
    ~Race();

    void waitForStart();
    void updateDistance(int idCaballo, int incremento);
    int getDistance(int idCaballo);
    bool hasWinner() const;
    void declareWinner(int idCaballo);

    void startRace();
    void addBet(const Bet& apuesta);
    void registerClient(ClientHandler* cliente);
    void removeClient(ClientHandler* cliente);
    void broadcast(const std::string& mensaje);

    int getWinnerId() const;
    int calculatePayout(const Bet& apuesta) const;
    std::string getStatus();
    std::string getBets();

private:
    int numCaballos;
    int meta;
    std::vector<int> distancias;
    mutable std::mutex mtxDistancias;

    std::atomic<bool> ganador{false};
    std::atomic<int> idGanador{-1};
    std::mutex mtxGanador;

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
