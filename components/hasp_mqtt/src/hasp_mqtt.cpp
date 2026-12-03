#include "hasp_mqtt.hpp"
#include "esp_log.h"
#include "hasp_event.hpp"
#include <cstring>

#include "Hasp.hpp"

static const char *TAG = "MQTT";

HaspMqtt::~HaspMqtt()
{
    stop();
}

// ---------------------------------------------------------------------------
// Config
// ---------------------------------------------------------------------------

esp_err_t HaspMqtt::get_config(JsonObject obj) const
{
    JsonObject mqtt = obj[name()].to<JsonObject>();

    std::string host, user, password, client_id;
    uint32_t port = 1883;

    if (!host_.empty())
        host = host_;
    else
        nvs_get_string("host", host);

    if (port_ != 0)
        port = port_;
    else
        nvs_get_u32("port", port);

    if (!user_.empty())
        user = user_;
    else
        nvs_get_string("user", user);

    nvs_get_string("password", password);  // only to know if set

    if (!client_id_.empty())
        client_id = client_id_;
    else
        nvs_get_string("client_id", client_id);

    mqtt["host"] = host;
    mqtt["port"] = port;
    mqtt["user"] = user;
    mqtt["password"] = "******";
    mqtt["client_id"] = client_id;

    // mode is handled by base later; for MVP you can store it the same way as other services
    return ESP_OK;
}

esp_err_t HaspMqtt::set_config(JsonObjectConst obj)
{
    JsonObjectConst mqtt = obj[name()] | obj;

    if (mqtt["host"].is<const char *>()) {
        host_ = mqtt["host"].as<std::string>();
        nvs_set_string("host", host_);
    }
    if (mqtt["port"].is<uint32_t>() || mqtt["port"].is<int>()) {
        port_ = mqtt["port"].as<uint32_t>();
        nvs_set_u32("port", port_);
    }
    if (mqtt["user"].is<const char *>()) {
        user_ = mqtt["user"].as<std::string>();
        nvs_set_string("user", user_);
    }
    if (mqtt["password"].is<const char *>()) {
        std::string pw = mqtt["password"].as<std::string>();
        if (pw != "******") {
            password_ = pw;
            nvs_set_string("password", password_);
        }
    }
    if (mqtt["client_id"].is<const char *>()) {
        client_id_ = mqtt["client_id"].as<std::string>();
        nvs_set_string("client_id", client_id_);
    }
    return ESP_OK;
}

esp_err_t HaspMqtt::load_from_nvs()
{
    nvs_get_string("host", host_);
    nvs_get_u32("port", port_);
    if (port_ == 0)
        port_ = 1883;
    nvs_get_string("user", user_);
    nvs_get_string("password", password_);
    nvs_get_string("client_id", client_id_);

    if (host_.empty()) {
        ESP_LOGW(TAG, "No MQTT host configured");
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

// ---------------------------------------------------------------------------
// Backend start/stop
// ---------------------------------------------------------------------------

esp_err_t HaspMqtt::start_backend()
{
    if (client_)
        return ESP_OK;

    if (host_.empty() && load_from_nvs() != ESP_OK) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_mqtt_client_config_t cfg = {};
    cfg.broker.address.uri = nullptr;  // use hostname + port
    cfg.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
    cfg.broker.address.hostname = host_.c_str();
    cfg.broker.address.port = port_;
    cfg.credentials.username = user_.empty() ? nullptr : user_.c_str();
    cfg.credentials.authentication.password = password_.empty() ? nullptr : password_.c_str();
    cfg.credentials.client_id = client_id_.empty() ? nullptr : client_id_.c_str();
    cfg.buffer.size = 2048;      // Receive buffer
    cfg.buffer.out_size = 1024;  // Transmit buffer

    // Simple URI build if you prefer one field later:
    // cfg.broker.address.uri = "mqtt://host:1883";

    client_ = esp_mqtt_client_init(&cfg);
    if (!client_)
        return ESP_ERR_NO_MEM;

    ESP_ERROR_CHECK(esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, mqtt_event_handler, this));

    esp_err_t err = esp_mqtt_client_start(client_);
    if (err != ESP_OK) {
        esp_mqtt_client_destroy(client_);
        client_ = nullptr;
        return err;
    }

    started_ = true;
    ESP_LOGI(TAG, "MQTT client starting → %s:%u", host_.c_str(), (unsigned)port_);
    return ESP_OK;
}

esp_err_t HaspMqtt::stop_backend()
{
    if (!client_) {
        started_ = false;
        connected_ = false;
        return ESP_OK;
    }

    esp_mqtt_client_stop(client_);
    esp_mqtt_client_destroy(client_);
    client_ = nullptr;
    started_ = false;
    connected_ = false;
    ESP_LOGI(TAG, "MQTT client stopped");
    return ESP_OK;
}

esp_err_t HaspMqtt::start()
{
    register_hasp_handlers();
    // For MVP: start when explicitly asked; network policy can call start_backend from on_network_up
    return start_backend();
}

esp_err_t HaspMqtt::stop()
{
    unregister_hasp_handlers();
    return stop_backend();
}

bool HaspMqtt::isRunning() const
{
    return started_;
}

esp_err_t HaspMqtt::publish(const char *topic, const char *data, int qos, bool retain)
{
    if (!client_ || !connected_ || !topic || !data)
        return ESP_ERR_INVALID_STATE;
    int msg_id = esp_mqtt_client_publish(client_, topic, data, 0, qos, retain);
    return (msg_id < 0) ? ESP_FAIL : ESP_OK;
}

// ---------------------------------------------------------------------------
// HASP events (network)
// ---------------------------------------------------------------------------

void HaspMqtt::register_hasp_handlers()
{
    if (handlers_registered_)
        return;

    esp_event_handler_instance_register(HASP_EVENT,
        HASP_EVENT_CONNECTED,
        &HaspMqtt::hasp_event_handler,
        this,
        &hasp_conn_inst_);
    esp_event_handler_instance_register(HASP_EVENT,
        HASP_EVENT_DISCONNECTED,
        &HaspMqtt::hasp_event_handler,
        this,
        &hasp_disc_inst_);

    handlers_registered_ = true;
}

void HaspMqtt::unregister_hasp_handlers()
{
    if (!handlers_registered_)
        return;

    if (hasp_conn_inst_) {
        esp_event_handler_instance_unregister(HASP_EVENT, HASP_EVENT_CONNECTED, hasp_conn_inst_);
        hasp_conn_inst_ = nullptr;
    }
    if (hasp_disc_inst_) {
        esp_event_handler_instance_unregister(HASP_EVENT, HASP_EVENT_DISCONNECTED, hasp_disc_inst_);
        hasp_disc_inst_ = nullptr;
    }
    handlers_registered_ = false;
}

void HaspMqtt::hasp_event_handler(void *arg, esp_event_base_t, int32_t id, void *)
{
    auto *self = static_cast<HaspMqtt *>(arg);
    if (id == HASP_EVENT_CONNECTED) {
        self->on_network_up();
    } else if (id == HASP_EVENT_DISCONNECTED) {
        self->on_network_down();
    }
}

void HaspMqtt::on_network_up()
{
    // MVP: always (re)start client when IP is up
    // Later: gate with ServiceMode KeepAlive / Once / Manual
    start_backend();
}

void HaspMqtt::on_network_down()
{
    stop_backend();
}

// ---------------------------------------------------------------------------
// MQTT client events
// ---------------------------------------------------------------------------

void HaspMqtt::mqtt_event_handler(void *arg, esp_event_base_t, int32_t id, void *data)
{
    auto *self = static_cast<HaspMqtt *>(arg);
    auto *event = static_cast<esp_mqtt_event_handle_t>(data);

    switch (static_cast<esp_mqtt_event_id_t>(id)) {
        case MQTT_EVENT_CONNECTED:
            self->on_mqtt_connected();
            break;

        case MQTT_EVENT_DISCONNECTED:
            self->on_mqtt_disconnected();
            break;

        case MQTT_EVENT_DATA:
            self->on_mqtt_data(event);
            break;

        case MQTT_EVENT_ERROR:
            ESP_LOGW(TAG, "MQTT error");
            break;

        default:
            break;
    }
}

/**
 * @brief Handles incoming `MQTT_EVENT_DATA` events and routes single vs. split frames.
 * @param event ESP-MQTT event handle containing topic, payload chunk, and offset metadata.
 */
void HaspMqtt::on_mqtt_data(esp_mqtt_event_handle_t event)
{
    if (!event) {
        return;
    }

    char topic_buf[128];
    const char *topic_ptr = nullptr;
    if (event->topic && event->topic_len > 0) {
        const size_t tlen = static_cast<size_t>(event->topic_len);
        const size_t copy_len = (tlen < sizeof(topic_buf) - 1) ? tlen : (sizeof(topic_buf) - 1);
        std::memcpy(topic_buf, event->topic, copy_len);
        topic_buf[copy_len] = '\0';
        topic_ptr = topic_buf;
    }

    const size_t chunk_len = (event->data && event->data_len > 0) ? static_cast<size_t>(event->data_len) : 0U;
    const size_t offset = (event->current_data_offset > 0) ? static_cast<size_t>(event->current_data_offset) : 0U;
    const size_t total_len =
        (event->total_data_len > 0) ? static_cast<size_t>(event->total_data_len) : (offset + chunk_len);
    const bool is_split = (offset > 0) || (total_len > chunk_len);

    if (offset == 0 && _writer.is_assembling()) {
        ESP_LOGW(TAG, "Aborting unfinished previous MQTT chunk stream before new message");
        _writer.abort_stream();
    }

    if (is_split) {
        if (offset > 0 && !_writer.is_assembling()) {
            ESP_LOGW(TAG,
                "Ignoring orphan MQTT chunk at offset %u with no active stream",
                static_cast<unsigned>(offset));
            return;
        }
        const uint32_t now_ms = static_cast<uint32_t>(xTaskGetTickCount() * portTICK_PERIOD_MS);
        handle_chunked_mqtt(topic_ptr, event->data, chunk_len, offset, total_len, now_ms);
    } else {
        handle_single_frame_mqtt(topic_ptr, event->data, chunk_len);
    }
}

/**
 * @brief Constructs and enqueues a complete single-frame MQTT `HaspMessage`.
 * @param topic Null-terminated topic string (may be `nullptr`).
 * @param data Pointer to payload bytes.
 * @param len Payload length in bytes.
 */
void HaspMqtt::handle_single_frame_mqtt(const char *topic, const char *data, size_t len)
{
    HaspMessage msg;
    if (!_writer.build_copied_bin(msg, topic, data, len, true, true)) {
        ESP_LOGE(TAG, "Failed to build single-frame MQTT HaspMessage (%u bytes)", static_cast<unsigned>(len));
        return;
    }

    if (!hasp.enqueue(msg)) {
        msg.release();
    }
}

/**
 * @brief Appends a chunk to the PSRAM reassembler and enqueues once the full payload arrives.
 * @param topic Topic string for the first chunk of a stream (may be `nullptr`).
 * @param data Pointer to chunk bytes.
 * @param chunk_len Number of bytes in `data`.
 * @param offset Byte offset of `data` within the full MQTT message.
 * @param total_len Total byte length of the full MQTT message.
 * @param now_ms Current monotonic timestamp in milliseconds for stream timeout tracking.
 */
void HaspMqtt::handle_chunked_mqtt(
    const char *topic, const char *data, size_t chunk_len, size_t offset, size_t total_len, uint32_t now_ms)
{
    const auto status = _writer.append_chunk(topic, data, chunk_len, now_ms);
    if (status != HaspMessageWriter::AppendStatus::Ok) {
        ESP_LOGE(TAG, "MQTT chunk append failed (%u)", static_cast<unsigned>(status));
        _writer.abort_stream();
        return;
    }

    if (offset + chunk_len >= total_len) {
        HaspMessage msg;
        if (_writer.finalize_chunked(msg)) {
            if (!hasp.enqueue(msg)) {
                msg.release();
            }
        }
    }
}

void HaspMqtt::subscribe_to_topics()
{
    std::string mqttNodeCommandTopic = "hasp/" + client_id_ + "/command/#";
    std::string mqttGroupCommandTopic = "hasp/plates/command/#";
    std::string mqttBroadcastCommandTopic = "hasp/broadcast/command/#";
    std::string mqttHassLwtTopic = "homeassistant/status";

    ESP_LOGI(TAG, "MQTT connected to %s with client ID %s", host_.c_str(), client_id_.c_str());

    ESP_LOGI(TAG, "Subscribing to topic: %s", mqttNodeCommandTopic.c_str());
    ESP_LOGI(TAG, "Subscribing to topic: %s", mqttGroupCommandTopic.c_str());
    ESP_LOGI(TAG, "Subscribing to topic: %s", mqttBroadcastCommandTopic.c_str());
    ESP_LOGI(TAG, "Subscribing to topic: %s", mqttHassLwtTopic.c_str());

    // Subscribe to incoming topics
    esp_mqtt_topic_t topics[4];

    topics[0].filter = mqttNodeCommandTopic.c_str();
    topics[0].qos = 0;

    topics[1].filter = mqttGroupCommandTopic.c_str();
    topics[1].qos = 0;

    topics[2].filter = mqttBroadcastCommandTopic.c_str();
    topics[2].qos = 0;

    topics[3].filter = mqttHassLwtTopic.c_str();
    topics[3].qos = 0;

    int err = esp_mqtt_client_subscribe_multiple(client_, topics, 4);
    if (err < 0) {
        ESP_LOGE(TAG, "Failed to subscribe to topics, error: %d", err);
    } else {
        ESP_LOGI(TAG, "Subscribed to topics successfully");
    }
}

void HaspMqtt::on_mqtt_connected()
{
    connected_ = true;
    ESP_LOGI(TAG, "MQTT connected");

    subscribe_to_topics();  // if you want to subscribe to topics, implement this method
    // MVP heartbeat
    publish("hasp/status", "online", 0, true);
}

void HaspMqtt::on_mqtt_disconnected()
{
    connected_ = false;
    ESP_LOGW(TAG, "MQTT disconnected");
}