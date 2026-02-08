/**
 * Cliente MQTT simplificado para Raspberry Pi Pico W
 * Suporta TLS/SSL para comunicação segura
 */

#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include <stdint.h>
#include <stdbool.h>

#define MQTT_MAX_PAYLOAD_SIZE 256

typedef struct {
    const char *broker_ip;
    uint16_t broker_port;
    const char *client_id;
    const char *username;
    const char *password;
    bool use_tls;
} mqtt_client_config_t;

typedef struct {
    mqtt_client_config_t config;
    void *connection; // Ponteiro interno para conexão
    bool connected;
} mqtt_client_t;

/**
 * Inicializa cliente MQTT e conecta ao broker
 * @param client Ponteiro para estrutura do cliente
 * @param config Configuração do cliente
 * @return 0 se sucesso, -1 se erro
 */
int mqtt_client_init(mqtt_client_t *client, mqtt_client_config_t *config);

/**
 * Publica mensagem em um tópico
 * @param client Ponteiro para estrutura do cliente
 * @param topic Tópico MQTT
 * @param payload Dados a publicar (string)
 * @return 0 se sucesso, -1 se erro
 */
int mqtt_client_publish(mqtt_client_t *client, const char *topic, const char *payload);

/**
 * Subscreve em um tópico
 * @param client Ponteiro para estrutura do cliente
 * @param topic Tópico MQTT
 * @return 0 se sucesso, -1 se erro
 */
int mqtt_client_subscribe(mqtt_client_t *client, const char *topic);

/**
 * Desconecta do broker
 * @param client Ponteiro para estrutura do cliente
 */
void mqtt_client_disconnect(mqtt_client_t *client);

/**
 * Verifica se está conectado
 * @param client Ponteiro para estrutura do cliente
 * @return true se conectado
 */
bool mqtt_client_is_connected(mqtt_client_t *client);

#endif // MQTT_CLIENT_H
