package main

import (
	"io"
	"log"
	"net/http"

	mqtt "github.com/eclipse/paho.mqtt.golang"
)

type MQTTClient struct {
	c mqtt.Client
}

func NewMQTTClient(brokersURIs []string, clientID string) MQTTClient {
	opts := mqtt.NewClientOptions()
	opts.SetClientID(clientID)

	for _, uri := range brokersURIs {
		opts.AddBroker(uri)
	}

	c := mqtt.NewClient(opts)

	token := c.Connect()
	if token.Wait() && token.Error() != nil {
		panic(token.Error())
	}

	return MQTTClient{c}
}

func (c *MQTTClient) Publish(topic string, msg []byte) error {
	token := c.c.Publish(topic, 1, true, msg)
	token.Wait()
	return token.Error()
}

type MCUHandlers struct {
	mqttClient *MQTTClient
}

func (h *MCUHandlers) ConfigureLED(w http.ResponseWriter, r *http.Request) {
	buf, err := io.ReadAll(r.Body)
	if err != nil {
		http.Error(w, "failed to read request body", http.StatusInternalServerError)
		return
	}

	err = h.mqttClient.Publish("mcu/config/leds", buf)
	if err != nil {
		http.Error(w, "failed to publish MQTT", http.StatusInternalServerError)
		return
	}

	w.WriteHeader(http.StatusOK)
}

func main() {
	mqttClient := NewMQTTClient(
		[]string{"tcp://mosquitto:1883"},
		"server",
	)

	mux := http.NewServeMux()

	h := &MCUHandlers{&mqttClient}
	mux.HandleFunc("POST /api/v1/mcu/config/led/", h.ConfigureLED)
	mux.Handle("GET /", http.FileServer(http.Dir("./static")))

	log.Fatal(http.ListenAndServe(":3000", mux))
}
