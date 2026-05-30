#include <iostream>
#include <vector>
#include <fstream>
#include <algorithm>
#include <mutex>
#include "httplib.h"    
#include "json.hpp"     
#include "vehiculo.h"   

using namespace std;
using namespace httplib;

vector<Vehiculo> vehiculos_db;
int proximo_id = 1;
mutex db_mutex;

//RUTA
const string archivo_datos = "C:/Users/Predat0r/source/repos/ARCHIVOS VEHICULO 2/ARCHIVOS VEHICULO 2/vehiculos.dat";

void guardar_vehiculos_con_lock_adquirido() {
    json j_array = json::array();
    for (const auto& v : vehiculos_db) {
        j_array.push_back(v);
    }

    ofstream archivo(archivo_datos);
    if (archivo.is_open()) {
        archivo << j_array.dump(4);
        archivo.close();
    }
    else {
        cerr << "Error al abrir " << archivo_datos << " para escritura." << endl;
    }
}

// Función para cargar los vehículos desde el archivo al iniciar el servidor.
void cargar_vehiculos() {
    lock_guard<mutex> lock(db_mutex); // Bloquea el mutex para esta operación

    ifstream archivo(archivo_datos);
    if (archivo.is_open()) {
        try {
            json j_array_leido;
            archivo >> j_array_leido;
            if (j_array_leido.is_array()) {
                vehiculos_db.clear();
                for (const auto& j_elem : j_array_leido) {
                    Vehiculo v = j_elem.get<Vehiculo>();
                    vehiculos_db.push_back(v);
                    if (v.id >= proximo_id) {
                        proximo_id = v.id + 1;
                    }
                }
                cout << "Se cargaron " << vehiculos_db.size() << " vehiculos desde el archivo." << endl;
            }
        }
        catch (const exception& e) {
            cerr << "Error al parsear el archivo JSON: " << e.what() << endl;
            cerr << "Se iniciará con una base de datos vacía." << endl;
        }
        archivo.close();
    }
    else {
        cout << "No se encontró el archivo " << archivo_datos << ". Se iniciará una base de datos vacía." << endl;
    }
}

int main() {
    cargar_vehiculos();

    Server svr;

    // Obtener todos los vehículos
    svr.Get("/vehiculos", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        lock_guard<mutex> lock(db_mutex);
        json j_res = json::array();
        for (const auto& v : vehiculos_db) {
            j_res.push_back(v);
        }
        res.set_content(j_res.dump(), "application/json; charset=utf-8");
        });

    // Obtener un vehículo específico por ID
    svr.Get(R"(/vehiculo/(\d+))", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_vehiculo = stoi(req.matches[1].str());

        lock_guard<mutex> lock(db_mutex);
        auto it = find_if(vehiculos_db.begin(), vehiculos_db.end(),
            [id_vehiculo](const Vehiculo& v) { return v.id == id_vehiculo; });

        if (it != vehiculos_db.end()) {
            json j_res = *it;
            res.set_content(j_res.dump(), "application/json; charset=utf-8");
        }
        else {
            res.status = 404;
            res.set_content("Vehiculo no encontrado", "text/plain; charset=utf-8");
        }
        });

    // Crear un nuevo vehículo
    svr.Post("/vehiculo", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        try {
            json j_body = json::parse(req.body);
            Vehiculo nuevo_v = j_body.get<Vehiculo>();

            lock_guard<mutex> lock(db_mutex);
            nuevo_v.id = proximo_id++;
            vehiculos_db.push_back(nuevo_v);

            guardar_vehiculos_con_lock_adquirido();

            json j_res = nuevo_v;
            res.status = 201; // Created
            res.set_content(j_res.dump(), "application/json; charset=utf-8");
        }
        catch (const exception& e) {
            res.status = 400; // Bad Request
            res.set_content(string("Error en los datos: ") + e.what(), "text/plain; charset=utf-8");
        }
        });

    // Actualizar un vehículo existente por ID
    svr.Put(R"(/vehiculo/(\d+))", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_vehiculo = stoi(req.matches[1].str());

        try {
            json j_actualizacion = json::parse(req.body);

            lock_guard<mutex> lock(db_mutex);
            auto it = find_if(vehiculos_db.begin(), vehiculos_db.end(),
                [id_vehiculo](const Vehiculo& v) { return v.id == id_vehiculo; });

            if (it != vehiculos_db.end()) {
                if (j_actualizacion.contains("modelo")) it->modelo = j_actualizacion["modelo"].get<string>();
                if (j_actualizacion.contains("descripcion")) it->descripcion = j_actualizacion["descripcion"].get<string>();
                if (j_actualizacion.contains("color")) it->color = j_actualizacion["color"].get<string>();
                if (j_actualizacion.contains("anio")) it->anio = j_actualizacion["anio"].get<int>();

                guardar_vehiculos_con_lock_adquirido();

                json j_res = *it;
                res.set_content(j_res.dump(), "application/json; charset=utf-8");
            }
            else {
                res.status = 404;
                res.set_content("Vehiculo no encontrado para actualizar", "text/plain; charset=utf-8");
            }
        }
        catch (const exception& e) {
            res.status = 400;
            res.set_content(string("Error en el formato de actualización: ") + e.what(), "text/plain; charset=utf-8");
        }
        });

    // Eliminar un vehículo por ID
    svr.Delete(R"(/vehiculo/(\d+))", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_vehiculo = stoi(req.matches[1].str());

        lock_guard<mutex> lock(db_mutex);
        auto it = find_if(vehiculos_db.begin(), vehiculos_db.end(),
            [id_vehiculo](const Vehiculo& v) { return v.id == id_vehiculo; });

        if (it != vehiculos_db.end()) {
            vehiculos_db.erase(it);
            guardar_vehiculos_con_lock_adquirido();
            res.status = 204;
        }
        else {
            res.status = 404;
            res.set_content("Vehiculo no encontrado", "text/plain; charset=utf-8");
        }
        });

    svr.Options(R"(.*)", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.status = 200;
        });

    cout << "Servidor API de Vehiculos iniciado en http://localhost:8080" << endl;
    svr.listen("0.0.0.0", 8080);

    return 0;
}