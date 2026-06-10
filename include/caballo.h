// Caballo.h
#ifndef CABALLO_H
#define CABALLO_H
#include <thread>
#include <atomic>
#include <memory>

class Race;  // declaración adelantada

class Horse {
public:
    Horse(int id, Race* carrera, int meta);
    ~Horse();

    void start();           // lanza el hilo interno
    void join();            // espera a que termine
    int getId() const;
    int getDistance() const; // consulta la distancia desde Race (seguro)

private:
    void run();             // función que ejecuta el hilo

    int id;
    Race* carrera;
    int metaDistancia;
    std::atomic<bool> corriendo{false};
    std::thread hilo;
};

#endif // CABALLO_H
