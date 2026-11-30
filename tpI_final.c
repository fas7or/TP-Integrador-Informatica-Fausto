//Repositorio: https://github.com/fas7or/TP-Integrador-Informatica-Fausto.git

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <curl/curl.h>
#include <time.h>

struct memory {
	char *response;
	size_t size;
};

static size_t cb(char *data, size_t size, size_t nmemb, void *clientp)
{
	size_t realsize = size * nmemb;
	struct memory *mem = clientp;
	
	char *ptr = realloc(mem->response, mem->size + realsize + 1);
	if(!ptr)
		return 0;
	
	mem->response = ptr;
	memcpy(&(mem->response[mem->size]), data, realsize);
	mem->size += realsize;
	mem->response[mem->size] = 0;
	
	return realsize;
}

int obtenerDato(char *json, char *clave, char *destino, int capacidad) // busca el valor asociado a una clave dentro de una cadena con formato JSON
{
	char *ubicacion = strstr(json, clave);
	
	if (ubicacion == NULL)
		return 0;
	
	ubicacion = strchr(ubicacion, ':');
	
	if (ubicacion == NULL)
		return 0;
	
	ubicacion++;
	
	while (*ubicacion == ' ' || *ubicacion == '\n' || *ubicacion == '\r' || *ubicacion == '\t') {
		ubicacion++;
	}
	
	if (*ubicacion == '"')
		ubicacion++;
	
	int i = 0;
	
	while (*ubicacion != '\0' && *ubicacion != '"' && *ubicacion != ',' && *ubicacion != '}' && *ubicacion != ']' && i < capacidad - 1) {
		destino[i] = *ubicacion;
		i++;
		ubicacion++;
	}
	
	destino[i] = '\0';
	return 1;
}

void registrarMensaje(char nombre[], char mensaje[])// registra en un archivo el nombre del usuario, su mensaje y la fecha y hora
{
	FILE *archivo;
	time_t ahora;
	struct tm *fecha;
	
	archivo = fopen("registro.txt", "a");
	
	if (archivo == NULL)
		return;
	
	ahora = time(NULL);
	fecha = localtime(&ahora);
	
	fprintf(archivo, "[%02d/%02d/%04d %02d:%02d:%02d] %s: %s\n", fecha->tm_mday, fecha->tm_mon + 1, fecha->tm_year + 1900, fecha->tm_hour, fecha->tm_min, fecha->tm_sec, nombre, mensaje);
	
	fclose(archivo);
}

int main(int argc, char *argv[]){
	
	char api_url[512];
	char update_id_str[64]; // almacena el identificador de actualización recibido como texto
	long update_id = 0;		// guarda el identificador numérico de la última actualización procesada
	char chat_id[64];
	char nombre[128];
	char mensaje[512];
	char respuesta[512];
	char url_respuesta[1024];
	
	if (argc < 2) {
		printf("Debe indicar el archivo del token.\n");
		return 1;
	}
	FILE *archivo;
	char token[256];
	
	archivo = fopen(argv[1], "r");
	
	if (archivo == NULL) {
		printf("No se pudo abrir el archivo del token.\n");
		return 1;
	}
	
	if (fgets(token, sizeof(token), archivo) == NULL) {
		
		printf("No se pudo leer el token.\n");
		fclose(archivo);
		return 1;
	}
	token[strcspn(token, "\r\n")] = '\0';
	fclose(archivo);
	printf("Token leido correctamente.\n");
	
	CURLcode res;						// variable que almacena el resultado de las operaciones de libcurl
	CURL *curl = curl_easy_init();		// inicializa una sesión de libcurl para realizar peticiones HTTP
	
	if (curl == NULL) {
		printf("No se pudo inicializar libcurl.\n");
		return 1;
	}
	
	while (1) {							// inicia un bucle infinito para que el bot consulte Telegram continuamente
		struct memory chunk = {0};
		
		snprintf(api_url, sizeof(api_url),
				 "https://api.telegram.org/bot%s/getUpdates?offset=%ld", token, update_id);
		
		curl_easy_setopt(curl, CURLOPT_URL, api_url);
		curl_easy_setopt(curl, CURLOPT_CAINFO, "C:\\msys64\\usr\\ssl\\cert.pem");
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, cb);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
		
		res = curl_easy_perform(curl); 	// ejecuta la petición HTTP y espera la respuesta de Telegram
		if (res != CURLE_OK)
			printf("Error: %s (codigo %d)\n", curl_easy_strerror(res), res);
		
		if (chunk.response != NULL) {
			printf("%s\n", chunk.response);
			
			if (obtenerDato(chunk.response, "update_id", update_id_str, sizeof(update_id_str))) {
				update_id = atol(update_id_str) + 1;			// convierte el identificador a número y suma 1 para consultar la siguiente actualización
			}
		}
		
		char *chat = NULL;
		char *datos_mensaje = NULL;
		
		if (chunk.response != NULL) {
			chat = strstr(chunk.response, "\"chat\"");
			datos_mensaje = strstr(chunk.response, "\"message\"");
		}
		
		if (chat != NULL && datos_mensaje != NULL) {
			
			obtenerDato(chat, "\"id\"", chat_id, sizeof(chat_id));
			
			obtenerDato(chat, "\"first_name\"", nombre, sizeof(nombre));
			
			obtenerDato(datos_mensaje, "\"text\"", mensaje, sizeof(mensaje));
			
			printf("Usuario: %s\n", nombre);
			printf("Chat ID: %s\n", chat_id);
			printf("Mensaje: %s\n", mensaje);
			
			registrarMensaje(nombre, mensaje);
			
			respuesta[0] = '\0';		// inicializa la respuesta como una cadena vacia
			
			if (strstr(mensaje, "hola") != NULL ||
				strstr(mensaje, "Hola") != NULL ||
				strstr(mensaje, "HOLA") != NULL) {
				snprintf(respuesta, sizeof(respuesta), "Hola, %s. Soy el bot de Informatica 1.", nombre);
				
			}
			else if (strstr(mensaje, "chau") != NULL ||
					 strstr(mensaje, "Chau") != NULL ||
					 strstr(mensaje, "CHAU") != NULL) {
				snprintf(respuesta, sizeof(respuesta), "Hasta luego, %s", nombre);
				
			}
			if (respuesta[0] != '\0') {
				
				char *texto_codificado = curl_easy_escape(curl, respuesta, 0);		// codifica el texto para que pueda incluirse correctamente dentro de una URL
				struct memory envio = {0};											// crea otra estructura para almacenar la respuesta que devuelva Telegram al enviar el mensaje
				
				if (texto_codificado != NULL) {
					
					snprintf(url_respuesta, sizeof(url_respuesta), "https://api.telegram.org/bot%s/sendMessage?chat_id=%s&text=%s", token, chat_id, texto_codificado);
					
					curl_easy_setopt(curl, CURLOPT_URL, url_respuesta);
					curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&envio);
					
					res = curl_easy_perform(curl);
					
					if (res != CURLE_OK)
						printf("Error al enviar mensaje: %d\n", res);
					else {
						printf("Respuesta preparada: %s\n", respuesta);
						registrarMensaje("BOT", respuesta);
						printf("Respuesta de Telegram: %s\n", envio.response);
					}
					
					free(envio.response);
					curl_free(texto_codificado);
				}
			}
			
			free(chunk.response);
			
		}
		sleep(2);
	}
	curl_easy_cleanup(curl);
}
	
	
	
