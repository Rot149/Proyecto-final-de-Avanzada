#include "server.h"
#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[]) {
    int port        = 8080;
    int numCaballos = 4;
    int meta        = 100;

    // FIX: capturar excepciones de stoi por argumentos inválidos
    try {
        if (argc >= 2) port        = std::stoi(argv[1]);
        if (argc >= 3) numCaballos = std::stoi(argv[2]);
        if (argc >= 4) meta        = std::stoi(argv[3]);
    } catch (const std::exception& e) {
        std::cerr << "Argumentos inválidos: " << e.what() << "\n";
        std::cerr << "Uso: " << argv[0] << " [puerto] [numCaballos] [meta]\n";
        return 1;
    }

    if (port <= 0 || port > 65535) {
        std::cerr << "Puerto inválido: " << port << "\n";
        return 1;
    }
    if (numCaballos <= 0) {
        std::cerr << "El número de caballos debe ser mayor que 0\n";
        return 1;
    }
    if (meta <= 0) {
        std::cerr << "La meta debe ser mayor que 0\n";
        return 1;
    }

    std::cout << "Iniciando servidor en puerto " << port
              << " con " << numCaballos << " caballos, meta=" << meta << "\n";

    Server server(port, numCaballos, meta);
    server.start();

    return 0;
}
