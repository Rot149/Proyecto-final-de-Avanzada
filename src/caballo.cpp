// Horse.cpp
#include "caballo.h"
#include "carrera.h"
#include <random>
#include <thread>
#include <chrono>

Horse::Horse(int id, Race* race, int meta) : id(id), race(race), metaDistancia(meta) {}

Horse::~Horse() {
    if (hilo.joinable()) {
        hilo.join();
    }
}

void Horse::start() {
    corriendo = true;
    hilo = std::thread(&Horse::run, this);
}

void Horse::join() {
    if (hilo.joinable()) {
        hilo.join();
    }
}

int Horse::getId() const {
    return id;
}

int Horse::getDistance() const {
    return race->getDistance(id);
}

void Horse::run() {
    race->waitForStart();

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> avance(1, 3);      // avance lento → carrera ~15s
    std::uniform_int_distribution<> espera(200, 500);  // pausa entre pasos (ms)

    while (!race->hasWinner()) {
        int incremento = avance(gen);
        race->updateDistance(id, incremento);
        if (race->getDistance(id) >= metaDistancia) {
            race->declareWinner(id);
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(espera(gen)));
    }
}
