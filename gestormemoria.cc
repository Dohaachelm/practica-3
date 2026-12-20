
#include <fstream>
#include <vector>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <algorithm>
#include <cstring>
using namespace std;

const int MEMORIA_TOTAL = 2000;   // tamaño total de la memoria
const int UNIDAD = 100;           // unidad minima de asignacion

// ---------------------------------------------------------------------------
// ESTRUCTURAS DE DATOS
// ---------------------------------------------------------------------------

// para lo que leo del fichero.
struct Peticion{
	string proceso;
	int llegada;
	int pedida;         // memoria que pide el proceso
	int memoria;        // memoria que se reserva (pedida redondeada a UNIDAD)
	int tiempo;
};

// una particion: ocupada por un proceso o un hueco.
struct Elemento{
	int comienzo;
	string proceso;     // "" si es hueco.
	int tamaño;
	int tiempo_restante;// 0 si es hueco.
	int llegada;        // (solo estadisticas) instante en que llego el proceso
	int entrada;        // (solo estadisticas) instante en que entro en memoria
};

// para el resumen final.
struct Resultado{
	string proceso;
	int llegada;
	int entrada;
	int salida;
	int tamaño;
};

// estado de la memoria en un instante (para el fichero y para el grafico).
struct Instantanea{
	int instante;
	vector<Elemento> memoria;
};

// ---------------------------------------------------------------------------
// LECTURA DEL FICHERO
// ---------------------------------------------------------------------------
int redondear(int cantidad){
	return ((cantidad + UNIDAD - 1) / UNIDAD) * UNIDAD;
}

bool leerPeticiones(string fichero, vector<Peticion> &peticiones){
	ifstream fich(fichero.c_str());
	bool leido = false;
	Peticion nueva;
	if(fich.is_open()){
		leido = true;
		fich >> nueva.proceso;
		while(!fich.eof()){
			fich >> nueva.llegada
			>> nueva.pedida
			>> nueva.tiempo;
			nueva.memoria = redondear(nueva.pedida);
			if(nueva.memoria > MEMORIA_TOTAL){
				cout << "Aviso: " << nueva.proceso << " necesita " << nueva.memoria
				<< " y no cabe nunca en memoria; se ignora." << endl;
			}
			else{
				peticiones.push_back(nueva);
			}
			fich >> nueva.proceso;
		}
		fich.close();
		// ordeno por llegada (stable_sort mantiene el orden del fichero si empatan)
		stable_sort(peticiones.begin(), peticiones.end(),
			[](const Peticion &a, const Peticion &b){ return a.llegada < b.llegada; });
	}
	return leido;
}

void imprimirPeticiones(const vector<Peticion> &peticiones){
	cout << "Peticiones leidas del fichero (proceso llegada pedida reserva tiempo)" << endl;
	for(Peticion p : peticiones){
		cout << p.proceso << " " << p.llegada << " " << p.pedida << " "
		<< p.memoria << " " << p.tiempo << endl;
	}
	cout << endl;
}

// ---------------------------------------------------------------------------
// ALGORITMOS DE ASIGNACION
// Devuelven la posicion (en el vector) del hueco elegido, o -1 si no cabe.
// En caso de empate se queda el hueco de menor direccion (el primero).
// ---------------------------------------------------------------------------
int buscarPeorHueco(const vector<Elemento> &memoria, const Peticion &pet){
	int pos = -1;
	for(int i = 0; i < (int)memoria.size(); i++){
		// si es un hueco en el que cabe
		if(memoria[i].proceso == "" && pet.memoria <= memoria[i].tamaño){
			// me quedo con el mas grande
			if(pos == -1 || memoria[i].tamaño > memoria[pos].tamaño){
				pos = i;
			}
		}
	}
	return pos;
}

int buscarMejorHueco(const vector<Elemento> &memoria, const Peticion &pet){
	int pos = -1;
	for(int i = 0; i < (int)memoria.size(); i++){
		// si es un hueco en el que cabe
		if(memoria[i].proceso == "" && pet.memoria <= memoria[i].tamaño){
			// me quedo con el mas pequeño
			if(pos == -1 || memoria[i].tamaño < memoria[pos].tamaño){
				pos = i;
			}
		}
	}
	return pos;
}

// ---------------------------------------------------------------------------
// OPERACIONES SOBRE LA MEMORIA
// ---------------------------------------------------------------------------
bool estaVacia(const vector<Elemento> &memoria){
	return memoria.size() == 1 && memoria[0].proceso == "";
}

// coloca la peticion en el hueco de la posicion pos.
void asignar(vector<Elemento> &memoria, int pos, const Peticion &pet, int instante){
	Elemento nuevo;
	nuevo.comienzo = memoria[pos].comienzo;
	nuevo.proceso = pet.proceso;
	nuevo.tamaño = pet.memoria;
	nuevo.tiempo_restante = pet.tiempo;
	nuevo.llegada = pet.llegada;
	nuevo.entrada = instante;
	if(memoria[pos].tamaño == pet.memoria){
		// ajuste exacto: el hueco entero pasa a ser del proceso
		memoria[pos] = nuevo;
	}
	else{
		// el proceso se queda con el principio y el resto sigue siendo hueco
		memoria[pos].comienzo += nuevo.tamaño;
		memoria[pos].tamaño -= nuevo.tamaño;
		memoria.insert(memoria.begin() + pos, nuevo);
	}
}

// une los huecos que esten pegados.
void fusionarHuecos(vector<Elemento> &memoria){
	int i = 0;
	while(i < (int)memoria.size() - 1){
		if(memoria[i].proceso == "" && memoria[i+1].proceso == ""){
			memoria[i].tamaño += memoria[i+1].tamaño;
			memoria.erase(memoria.begin() + i + 1);
		}
		else{
			i++;
		}
	}
}

// pasa un instante para los procesos en memoria: los que terminan salen.
// devuelve true si ha salido alguno.
bool limpiar(vector<Elemento> &memoria, int instante, vector<Resultado> &resultados){
	bool salio = false;
	for(int i = 0; i < (int)memoria.size(); i++){
		// si no es un hueco.
		if(memoria[i].proceso != ""){
			memoria[i].tiempo_restante--;
			if(memoria[i].tiempo_restante == 0){
				cout << "  t=" << instante << " sale " << memoria[i].proceso
				<< " (libera " << memoria[i].tamaño << ")" << endl;
				resultados.push_back({memoria[i].proceso, memoria[i].llegada,
					memoria[i].entrada, instante, memoria[i].tamaño});
				memoria[i].proceso = "";
				salio = true;
			}
		}
	}
	if(salio){
		fusionarHuecos(memoria);
	}
	return salio;
}

// ---------------------------------------------------------------------------
// SALIDA: TEXTO, CONSOLA Y GRAFICO
// ---------------------------------------------------------------------------
string formatoLinea(int instante, const vector<Elemento> &memoria){
	ostringstream linea;
	linea << instante;
	for(Elemento e : memoria){
		linea << " [" << e.comienzo << " " << (e.proceso == "" ? "hueco" : e.proceso)
		<< " " << e.tamaño << "]";
	}
	return linea.str();
}

// dibuja la memoria en una linea: cada 100 unidades ocupan 4 caracteres.
string barraTexto(const vector<Elemento> &memoria){
	string barra = "";
	for(Elemento e : memoria){
		int ancho = e.tamaño / UNIDAD * 4 - 1;
		string etiqueta;
		if(e.proceso == ""){
			etiqueta = string(ancho, '.');
		}
		else{
			etiqueta = e.proceso;
			int sobra = ancho - (int)etiqueta.size();
			if(sobra < 0){
				etiqueta = etiqueta.substr(0, ancho);
				sobra = 0;
			}
			etiqueta = string(sobra / 2, '#') + etiqueta + string(sobra - sobra / 2, '#');
		}
		barra += "|" + etiqueta;
	}
	return barra + "|";
}

void guardarParticiones(const vector<Instantanea> &historial, string fichero){
	ofstream f(fichero.c_str());
	for(Instantanea s : historial){
		f << formatoLinea(s.instante, s.memoria) << endl;
	}
	f.close();
}

// color distinto para cada nombre de proceso (por orden de aparicion).
string colorProceso(const string &nombre, vector<string> &nombres){
	const char *paleta[] = {"#6fa8dc", "#f6b26b", "#93c47d", "#e06666", "#b4a7d6", "#ffd966",
		"#76a5af", "#c27ba0", "#a4c2f4", "#d9ead3", "#f9cb9c", "#b6d7a8"};
	int k = -1;
	for(int i = 0; i < (int)nombres.size(); i++){
		if(nombres[i] == nombre){
			k = i;
		}
	}
	if(k == -1){
		nombres.push_back(nombre);
		k = nombres.size() - 1;
	}
	return paleta[k % 12];
}

// grafico en SVG: una columna por instante, direccion 0 arriba y 2000 abajo.
void guardarGrafico(const vector<Instantanea> &historial, string titulo, string fichero){
	const int ANCHO_COL = 64, MARGEN_IZQ = 60, MARGEN_SUP = 50, ALTO = 700;
	const double ESCALA = (double)ALTO / MEMORIA_TOTAL;
	int ancho = MARGEN_IZQ + ANCHO_COL * (int)historial.size() + 20;
	int alto = MARGEN_SUP + ALTO + 50;
	vector<string> nombres;
	ofstream f(fichero.c_str());
	f << "<svg xmlns='http://www.w3.org/2000/svg' width='" << ancho << "' height='" << alto
	<< "' font-family='Arial' font-size='11'>\n";
	f << "<defs><pattern id='h' width='6' height='6' patternUnits='userSpaceOnUse'"
	<< " patternTransform='rotate(45)'><rect width='6' height='6' fill='#eeeeee'/>"
	<< "<line x1='0' y1='0' x2='0' y2='6' stroke='#bbbbbb' stroke-width='1.5'/></pattern></defs>\n";
	f << "<rect width='100%' height='100%' fill='white'/>\n";
	f << "<text x='" << ancho / 2 << "' y='28' text-anchor='middle' font-size='16' font-weight='bold'>"
	<< titulo << "</text>\n";
	// eje de direcciones
	for(int d = 0; d <= MEMORIA_TOTAL; d += UNIDAD){
		int y = MARGEN_SUP + (int)(d * ESCALA);
		f << "<text x='" << MARGEN_IZQ - 6 << "' y='" << y + 4 << "' text-anchor='end' fill='#555'>" << d << "</text>\n";
	}
	for(int c = 0; c < (int)historial.size(); c++){
		int x = MARGEN_IZQ + c * ANCHO_COL + 3;
		for(Elemento e : historial[c].memoria){
			int y = MARGEN_SUP + (int)(e.comienzo * ESCALA);
			int h = (int)(e.tamaño * ESCALA);
			string relleno = (e.proceso == "") ? "url(#h)" : colorProceso(e.proceso, nombres);
			f << "<rect x='" << x << "' y='" << y << "' width='" << ANCHO_COL - 6 << "' height='" << h
			<< "' fill='" << relleno << "' stroke='black' stroke-width='0.8'/>\n";
			if(e.tamaño >= 200 || e.proceso != ""){
				f << "<text x='" << x + (ANCHO_COL - 6) / 2 << "' y='" << y + h / 2 - 2
				<< "' text-anchor='middle'>" << (e.proceso == "" ? "hueco" : e.proceso) << "</text>\n";
				f << "<text x='" << x + (ANCHO_COL - 6) / 2 << "' y='" << y + h / 2 + 11
				<< "' text-anchor='middle' fill='#333'>" << e.tamaño << "</text>\n";
			}
		}
		f << "<text x='" << x + (ANCHO_COL - 6) / 2 << "' y='" << MARGEN_SUP + ALTO + 18
		<< "' text-anchor='middle'>" << historial[c].instante << "</text>\n";
	}
	f << "<text x='" << ancho / 2 << "' y='" << alto - 8 << "' text-anchor='middle' fill='#555'>"
	<< "Instante de tiempo</text>\n";
	f << "</svg>\n";
	f.close();
}

void mostrarResumen(vector<Resultado> resultados){
	stable_sort(resultados.begin(), resultados.end(),
		[](const Resultado &a, const Resultado &b){
			return a.llegada < b.llegada || (a.llegada == b.llegada && a.entrada < b.entrada);
		});
	cout << left << setw(7) << "Proc." << right << setw(9) << "Llegada" << setw(9) << "Entra"
	<< setw(9) << "Sale" << setw(9) << "Reserva" << setw(9) << "Espera" << endl;
	int espera_total = 0, ultimo = 0;
	for(Resultado r : resultados){
		cout << left << setw(7) << r.proceso << right << setw(9) << r.llegada << setw(9) << r.entrada
		<< setw(9) << r.salida << setw(9) << r.tamaño << setw(9) << r.entrada - r.llegada << endl;
		espera_total += r.entrada - r.llegada;
		ultimo = max(ultimo, r.salida);
	}
	if(!resultados.empty()){
		cout << fixed << setprecision(2) << "Espera media: "
		<< (double)espera_total / resultados.size() << endl;
		cout << "Finalizacion del ultimo proceso: t=" << ultimo << endl;
	}
}

// ---------------------------------------------------------------------------
// SIMULACION
// En cada instante:
//   1) salen los procesos que terminan (y se fusionan los huecos),
//   2) se intenta cargar, por orden de llegada, a los que ya han llegado.
//      Los que no caben esperan en el vector de peticiones.
// Si ha habido cambios se guarda el estado de la memoria.
// ---------------------------------------------------------------------------
void gestor(vector<Peticion> peticiones, string algoritmo){
	vector<Elemento> memoria;
	vector<Instantanea> historial;
	vector<Resultado> resultados;
	int instante, i, pos;
	bool cambio;

	memoria.push_back({0, "", MEMORIA_TOTAL, 0, 0, 0});
	instante = 0;
	while(!peticiones.empty() || !estaVacia(memoria)){
		// 1) salidas
		cambio = limpiar(memoria, instante, resultados);
		// 2) entradas
		i = 0;
		while(i < (int)peticiones.size()){
			// si ya le toca.
			if(peticiones[i].llegada <= instante){
				if(algoritmo == "peor"){
					pos = buscarPeorHueco(memoria, peticiones[i]);
				}
				else{
					pos = buscarMejorHueco(memoria, peticiones[i]);
				}
				if(pos == -1){
					if(peticiones[i].llegada == instante){
						cout << "  t=" << instante << " " << peticiones[i].proceso
						<< " no cabe y queda en espera" << endl;
					}
					i++;
				}
				else{
					cout << "  t=" << instante << " entra " << peticiones[i].proceso
					<< " (reserva " << peticiones[i].memoria << ")";
					if(peticiones[i].llegada < instante){
						cout << " tras esperar " << instante - peticiones[i].llegada;
					}
					cout << endl;
					asignar(memoria, pos, peticiones[i], instante);
					peticiones.erase(peticiones.begin() + i);
					cambio = true;
				}
			}
			else{
				i++;
			}
		}
		if(cambio){
			historial.push_back({instante, memoria});
			cout << "         " << barraTexto(memoria) << endl;
			cout << "         " << formatoLinea(instante, memoria) << endl << endl;
		}
		instante++;
	}
	mostrarResumen(resultados);
	guardarParticiones(historial, "particiones.txt");
	cout << endl << "Estados de memoria guardados en particiones.txt" << endl;
	guardarGrafico(historial, string("Gestion de memoria - ") + (algoritmo == "peor" ? "Peor hueco" : "Mejor hueco"),
		"memoria.svg");
	cout << "Grafico guardado en memoria.svg (abrir con el navegador)" << endl;
}

// ---------------------------------------------------------------------------
// PROGRAMA PRINCIPAL
// ---------------------------------------------------------------------------
void ejecutar(string fichero, string algoritmo){
	vector<Peticion> peticiones;
	if(leerPeticiones(fichero, peticiones)){
		imprimirPeticiones(peticiones);
		cout << "=== Simulacion con " << (algoritmo == "peor" ? "peor" : "mejor") << " hueco ===" << endl << endl;
		gestor(peticiones, algoritmo);
	}
	else{
		cout << "Error al leer el fichero " << fichero << endl;
	}
}

int main(int argc, char *argv[]){
	string fichero, opcion;
	if(argc == 3){
		if(strcmp(argv[2], "peor") != 0 && strcmp(argv[2], "mejor") != 0){
			cout << "Error en algoritmo (peor o mejor)" << endl;
		}
		else{
			ejecutar(argv[1], argv[2]);
		}
	}
	else if(argc == 1){
		do{
			cout << "==============================================" << endl;
			cout << "  GESTOR DE MEMORIA - particiones dinamicas" << endl;
			cout << "==============================================" << endl;
			cout << "  1. Peor hueco" << endl;
			cout << "  2. Mejor hueco" << endl;
			cout << "  3. Salir" << endl;
			cout << "Elige una opcion: ";
			cin >> opcion;
			if(opcion == "1" || opcion == "2"){
				cout << "Fichero de procesos: ";
				cin >> fichero;
				ejecutar(fichero, opcion == "1" ? "peor" : "mejor");
				cout << endl;
			}
			else if(opcion != "3"){
				cout << "Opcion no valida." << endl << endl;
			}
		}while(opcion != "3");
	}
	else{
		cout << "Error en los argumentos" << endl;
	}
	return 0;
}
