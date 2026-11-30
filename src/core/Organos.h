#ifndef ORGANOS_H
#define ORGANOS_H
// =====================================================================
//  Organos.h  -  Lee organos_info.txt y relaciona cada malla de Assimp
//                con la información de su órgano.
//  Formato de cada línea:  objeto|organo|sistema|seleccionable|info
// =====================================================================
#include <string>
#include <vector>
#include <unordered_map>
#include <fstream>
#include <iostream>

struct OrganInfo {
    std::string nombre;
    std::string sistema;
    std::string info;
    bool seleccionable = true;
};

class Organos {
public:
    std::unordered_map<std::string, OrganInfo> tabla;

    bool cargar(const std::string& ruta) {
        std::ifstream f(ruta);
        if (!f) {
            std::cout << "No se encontro " << ruta << std::endl;
            return false;
        }
        std::string linea;
        while (std::getline(f, linea)) {
            if (!linea.empty() && linea.back() == '\r') linea.pop_back();
            if (linea.empty() || linea[0] == '#') continue;

            std::vector<std::string> c;
            size_t ini = 0, pos;
            while (c.size() < 4 && (pos = linea.find('|', ini)) != std::string::npos) {
                c.push_back(linea.substr(ini, pos - ini));
                ini = pos + 1;
            }
            c.push_back(linea.substr(ini));      // el resto es la info
            if (c.size() < 5) continue;

            OrganInfo o;
            o.nombre = c[1];
            o.sistema = c[2];
            o.seleccionable = (c[3] != "0");
            o.info = c[4];
            tabla[c[0]] = o;
        }
        std::cout << "Info de organos cargada: " << tabla.size() << " objetos" << std::endl;
        return true;
    }

    // Busca por nombre exacto; si no lo encuentra, usa la clave más larga
    // con la que empiece el nombre (p. ej. "Femur_Der_Mesh.001" -> "Femur_Der").
    const OrganInfo* buscar(const std::string& nombreMalla) const {
        auto it = tabla.find(nombreMalla);
        if (it != tabla.end()) return &it->second;

        const OrganInfo* mejor = nullptr;
        size_t largo = 0;
        for (const auto& par : tabla) {
            const std::string& k = par.first;
            if (k.size() > largo && nombreMalla.compare(0, k.size(), k) == 0) {
                mejor = &par.second;
                largo = k.size();
            }
        }
        return mejor;
    }
};

#endif
