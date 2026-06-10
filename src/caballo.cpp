// Caballo.cpp
#include "caballo.h"
#include "carrera.h"
#include <random>
#include <thread>
#include <chrono>

Horse::Horse(int id, Race* carrera, int meta) : id(id), carrera(carrera), metaDistancia(meta) {}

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
    return carrera->getDistance(id);
}

void Horse::run() {
    carrera->waitForStart();

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> avance(1, 3);      // avance lento → carrera ~15s
    std::uniform_int_distribution<> espera(200, 500);  // pausa entre pasos (ms)

    while (!carrera->hasWinner()) {
        int incremento = avance(gen);
        carrera->updateDistance(id, incremento);
        if (carrera->getDistance(id) >= metaDistancia) {
            carrera->declareWinner(id);
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(espera(gen)));
    }
}
