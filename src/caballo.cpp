// Caballo.cpp
#include "caballo.h"
#include "carrera.h"
#include <random>
#include <thread>
#include <chrono>
#include <cstdint>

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

    // Semilla compuesta: entropia del SO + id del caballo + tiempo de alta resolución
    std::random_device rd;
    uint64_t seed = static_cast<uint64_t>(rd())
                  ^ (static_cast<uint64_t>(id) << 32)
                  ^ static_cast<uint64_t>(
                        std::chrono::high_resolution_clock::now()
                            .time_since_epoch().count());

    // Motor Mersenne Twister 19937 inicializado con la semilla compuesta
    std::mt19937_64 gen(seed);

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
