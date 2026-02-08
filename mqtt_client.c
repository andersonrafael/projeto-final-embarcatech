/**
 * Implementação do cliente MQTT
 * Nota: Esta é uma implementação simplificada
 * Para produção, recomenda-se usar bibliotecas como paho-mqtt ou lwmqtt
 */

#include "mqtt_client.h"
#include "pico/stdlib.h"
#include "lwip/tcp.h"
#include "lwip/dns.h"
#include "lwip/altcp_tls.h"
#include <stdio.h>
#include <string.h>

// Estrutura interna de conexão
typedef struct {
    struct altcp_pcb *pcb;
    bool connected;
    uint16_t packet_id;
} mqtt_connection_t;

// Tipos de pacotes MQTT
#define MQTT_CONNECT     0x10
#define MQTT_CONNACK     0x20
#define MQTT_PUBLISH     0x30
#define MQTT_SUBSCRIBE   0x82
#define MQTT_PINGREQ     0xC0
#define MQTT_PINGRESP    0xD0

// Função auxiliar para codificar tamanho variável
static int encode_remaining_length(uint8_t *buf, uint32_t length) {
    int i = 0;
    do {
        uint8_t byte = length % 128;
        length /= 128;
        if (length > 0) {
            byte |= 0x80;
        }
        buf[i++] = byte;
    } while (length > 0);
    return i;
}

// Callbacks TCP
static err_t mqtt_tcp_connected(void *arg, struct altcp_pcb *pcb, err_t err) {
    mqtt_connection_t *conn = (mqtt_connection_t *)arg;
    
    if (err != ERR_OK) {
        printf("[MQTT] Erro na conexão TCP: %d\n", err);
        return err;
    }
    
    printf("[MQTT] TCP conectado\n");
    return ERR_OK;
}

static err_t mqtt_tcp_recv(void *arg, struct altcp_pcb *pcb, struct pbuf *p, err_t err) {
    if (p == NULL) {
        // Conexão fechada
        printf("[MQTT] Conexão fechada pelo servidor\n");
        return ERR_OK;
    }
    
    // Processa dados recebidos (simplificado)
    altcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    
    return ERR_OK;
}

int mqtt_client_init(mqtt_client_t *client, mqtt_client_config_t *config) {
    client->config = *config;
    client->connected = false;
    
    mqtt_connection_t *conn = malloc(sizeof(mqtt_connection_t));
    if (!conn) {
        printf("[MQTT] Erro ao alocar memória\n");
        return -1;
    }
    
    conn->connected = false;
    conn->packet_id = 1;
    client->connection = conn;
    
    // Cria PCB TCP
    if (config->use_tls) {
        // TLS/SSL
        struct altcp_tls_config *tls_config = altcp_tls_create_config_client(NULL, 0);
        conn->pcb = altcp_tls_new(tls_config, IPADDR_TYPE_V4);
    } else {
        // TCP simples
        conn->pcb = altcp_tcp_new();
    }
    
    if (!conn->pcb) {
        printf("[MQTT] Erro ao criar PCB\n");
        free(conn);
        return -1;
    }
    
    // Configura callbacks
    altcp_arg(conn->pcb, conn);
    altcp_recv(conn->pcb, mqtt_tcp_recv);
    
    // Conecta ao broker
    ip_addr_t broker_ip;
    if (!ipaddr_aton(config->broker_ip, &broker_ip)) {
        printf("[MQTT] IP inválido: %s\n", config->broker_ip);
        altcp_close(conn->pcb);
        free(conn);
        return -1;
    }
    
    err_t err = altcp_connect(conn->pcb, &broker_ip, config->broker_port, mqtt_tcp_connected);
    if (err != ERR_OK) {
        printf("[MQTT] Erro ao conectar: %d\n", err);
        altcp_close(conn->pcb);
        free(conn);
        return -1;
    }
    
    // Aguarda conexão TCP
    sleep_ms(1000);
    
    // Envia pacote CONNECT
    uint8_t connect_packet[128];
    int pos = 0;
    
    // Fixed header
    connect_packet[pos++] = MQTT_CONNECT;
    
    // Calcula tamanho do payload
    uint16_t client_id_len = strlen(config->client_id);
    uint16_t username_len = config->username ? strlen(config->username) : 0;
    uint16_t password_len = config->password ? strlen(config->password) : 0;
    
    uint32_t remaining_length = 10 + 2 + client_id_len;
    if (config->username) remaining_length += 2 + username_len;
    if (config->password) remaining_length += 2 + password_len;
    
    pos += encode_remaining_length(connect_packet + pos, remaining_length);
    
    // Protocol name
    connect_packet[pos++] = 0x00;
    connect_packet[pos++] = 0x04;
    memcpy(connect_packet + pos, "MQTT", 4);
    pos += 4;
    
    // Protocol level (MQTT 3.1.1)
    connect_packet[pos++] = 0x04;
    
    // Connect flags
    uint8_t flags = 0x02; // Clean session
    if (config->username) flags |= 0x80;
    if (config->password) flags |= 0x40;
    connect_packet[pos++] = flags;
    
    // Keep alive
    connect_packet[pos++] = 0x00;
    connect_packet[pos++] = 0x3C; // 60 segundos
    
    // Client ID
    connect_packet[pos++] = (client_id_len >> 8) & 0xFF;
    connect_packet[pos++] = client_id_len & 0xFF;
    memcpy(connect_packet + pos, config->client_id, client_id_len);
    pos += client_id_len;
    
    // Username
    if (config->username) {
        connect_packet[pos++] = (username_len >> 8) & 0xFF;
        connect_packet[pos++] = username_len & 0xFF;
        memcpy(connect_packet + pos, config->username, username_len);
        pos += username_len;
    }
    
    // Password
    if (config->password) {
        connect_packet[pos++] = (password_len >> 8) & 0xFF;
        connect_packet[pos++] = password_len & 0xFF;
        memcpy(connect_packet + pos, config->password, password_len);
        pos += password_len;
    }
    
    // Envia pacote
    err = altcp_write(conn->pcb, connect_packet, pos, TCP_WRITE_FLAG_COPY);
    if (err != ERR_OK) {
        printf("[MQTT] Erro ao enviar CONNECT: %d\n", err);
        return -1;
    }
    
    altcp_output(conn->pcb);
    
    sleep_ms(500);
    
    client->connected = true;
    conn->connected = true;
    
    printf("[MQTT] Cliente conectado\n");
    return 0;
}

int mqtt_client_publish(mqtt_client_t *client, const char *topic, const char *payload) {
    if (!client->connected) {
        return -1;
    }
    
    mqtt_connection_t *conn = (mqtt_connection_t *)client->connection;
    
    uint16_t topic_len = strlen(topic);
    uint16_t payload_len = strlen(payload);
    
    uint8_t publish_packet[MQTT_MAX_PAYLOAD_SIZE];
    int pos = 0;
    
    // Fixed header
    publish_packet[pos++] = MQTT_PUBLISH; // QoS 0
    
    // Remaining length
    uint32_t remaining_length = 2 + topic_len + payload_len;
    pos += encode_remaining_length(publish_packet + pos, remaining_length);
    
    // Topic
    publish_packet[pos++] = (topic_len >> 8) & 0xFF;
    publish_packet[pos++] = topic_len & 0xFF;
    memcpy(publish_packet + pos, topic, topic_len);
    pos += topic_len;
    
    // Payload
    memcpy(publish_packet + pos, payload, payload_len);
    pos += payload_len;
    
    // Envia pacote
    err_t err = altcp_write(conn->pcb, publish_packet, pos, TCP_WRITE_FLAG_COPY);
    if (err != ERR_OK) {
        printf("[MQTT] Erro ao publicar: %d\n", err);
        return -1;
    }
    
    altcp_output(conn->pcb);
    
    return 0;
}

int mqtt_client_subscribe(mqtt_client_t *client, const char *topic) {
    if (!client->connected) {
        return -1;
    }
    
    mqtt_connection_t *conn = (mqtt_connection_t *)client->connection;
    
    uint16_t topic_len = strlen(topic);
    uint8_t subscribe_packet[128];
    int pos = 0;
    
    // Fixed header
    subscribe_packet[pos++] = MQTT_SUBSCRIBE;
    
    // Remaining length
    uint32_t remaining_length = 2 + 2 + topic_len + 1;
    pos += encode_remaining_length(subscribe_packet + pos, remaining_length);
    
    // Packet ID
    subscribe_packet[pos++] = (conn->packet_id >> 8) & 0xFF;
    subscribe_packet[pos++] = conn->packet_id & 0xFF;
    conn->packet_id++;
    
    // Topic
    subscribe_packet[pos++] = (topic_len >> 8) & 0xFF;
    subscribe_packet[pos++] = topic_len & 0xFF;
    memcpy(subscribe_packet + pos, topic, topic_len);
    pos += topic_len;
    
    // QoS
    subscribe_packet[pos++] = 0x00;
    
    // Envia pacote
    err_t err = altcp_write(conn->pcb, subscribe_packet, pos, TCP_WRITE_FLAG_COPY);
    if (err != ERR_OK) {
        printf("[MQTT] Erro ao subscrever: %d\n", err);
        return -1;
    }
    
    altcp_output(conn->pcb);
    
    return 0;
}

void mqtt_client_disconnect(mqtt_client_t *client) {
    if (!client->connected) {
        return;
    }
    
    mqtt_connection_t *conn = (mqtt_connection_t *)client->connection;
    
    if (conn->pcb) {
        altcp_close(conn->pcb);
    }
    
    free(conn);
    client->connection = NULL;
    client->connected = false;
}

bool mqtt_client_is_connected(mqtt_client_t *client) {
    return client->connected;
}
