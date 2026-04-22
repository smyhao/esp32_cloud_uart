package management

import (
	"errors"
	"fmt"
	"net"
	"strconv"
	"strings"
	"time"

	"cloud_uart_manager/internal/protocol"
)

const defaultReadSize = 4096

var ErrUnexpectedResponse = errors.New("unexpected device response")

type Client struct {
	Timeout time.Duration
	UDPPort int
}

func NewClient(timeout time.Duration, udpPort int) *Client {
	if timeout <= 0 {
		timeout = 2 * time.Second
	}
	if udpPort <= 0 {
		udpPort = 9090
	}
	return &Client{
		Timeout: timeout,
		UDPPort: udpPort,
	}
}

func (c *Client) Auth(deviceIP, user, pass string) (string, error) {
	msg := protocol.BuildMessage(protocol.AuthRequest, map[string]string{
		"user": user,
		"pass": pass,
	})
	reply, err := c.send(deviceIP, msg)
	if err != nil {
		return "", err
	}
	cmd, fields, err := protocol.ParseMessage(reply)
	if err != nil {
		return "", err
	}
	if cmd == protocol.AuthFail {
		return "", protocol.ErrAuthFailed
	}
	if cmd != protocol.AuthOK {
		return "", fmt.Errorf("%w: %s", ErrUnexpectedResponse, cmd)
	}
	token := fields["token"]
	if strings.TrimSpace(token) == "" {
		return "", fmt.Errorf("%w: auth token is empty", ErrUnexpectedResponse)
	}
	return token, nil
}

func (c *Client) GetConfig(deviceIP, token string) (map[string]string, error) {
	reply, err := c.send(deviceIP, protocol.BuildMessage(protocol.ConfigGet, map[string]string{
		"token": token,
	}))
	if err != nil {
		return nil, err
	}

	cmd, fields, err := protocol.ParseMessage(reply)
	if err != nil {
		return nil, err
	}
	switch cmd {
	case protocol.OK:
		return fields, nil
	case protocol.AuthFail:
		return nil, protocol.ErrAuthFailed
	case protocol.Fail:
		// In current firmware, CONFIG_GET failure is mainly session/token invalid.
		if strings.TrimSpace(fields["error"]) == "" {
			return nil, protocol.ErrAuthFailed
		}
		return nil, fmt.Errorf("%w: %s", protocol.ErrCommandFailed, strings.TrimSpace(fields["error"]))
	default:
		return nil, fmt.Errorf("%w: %s", ErrUnexpectedResponse, cmd)
	}
}

func (c *Client) SetConfig(deviceIP, token, key, value string) error {
	reply, err := c.send(deviceIP, protocol.BuildMessage(protocol.ConfigSet, map[string]string{
		"token": token,
		"key":   key,
		"value": value,
	}))
	if err != nil {
		return err
	}
	return parseSimpleStatus(reply)
}

func (c *Client) SaveConfig(deviceIP, token string) error {
	reply, err := c.send(deviceIP, protocol.BuildMessage(protocol.SaveRequest, map[string]string{
		"token": token,
	}))
	if err != nil {
		return err
	}
	return parseSimpleStatus(reply)
}

func (c *Client) RebootDevice(deviceIP, token string) error {
	reply, err := c.send(deviceIP, protocol.BuildMessage(protocol.RebootRequest, map[string]string{
		"token": token,
	}))
	if err != nil {
		return err
	}
	return parseSimpleStatus(reply)
}

func (c *Client) TriggerOTA(deviceIP, token, url string) error {
	reply, err := c.send(deviceIP, protocol.BuildMessage(protocol.OTARequest, map[string]string{
		"token": token,
		"url":   url,
	}))
	if err != nil {
		return err
	}

	cmd, fields, err := protocol.ParseMessage(reply)
	if err != nil {
		return err
	}
	switch cmd {
	case protocol.OTAStarting, protocol.OK:
		return nil
	case protocol.AuthFail:
		return protocol.ErrAuthFailed
	case protocol.Fail:
		errorText := strings.TrimSpace(fields["error"])
		if errorText == "" {
			return protocol.ErrAuthFailed
		}
		return fmt.Errorf("%w: %s", protocol.ErrCommandFailed, errorText)
	default:
		return fmt.Errorf("%w: %s", ErrUnexpectedResponse, cmd)
	}
}

func (c *Client) send(deviceIP, message string) (string, error) {
	host := strings.TrimSpace(deviceIP)
	if host == "" {
		return "", errors.New("device ip is required")
	}

	remoteAddr, err := net.ResolveUDPAddr("udp4", net.JoinHostPort(host, strconv.Itoa(c.UDPPort)))
	if err != nil {
		return "", fmt.Errorf("resolve udp address failed: %w", err)
	}

	conn, err := net.DialUDP("udp4", nil, remoteAddr)
	if err != nil {
		return "", fmt.Errorf("dial udp failed: %w", err)
	}
	defer conn.Close()

	if err := conn.SetDeadline(time.Now().Add(c.Timeout)); err != nil {
		return "", fmt.Errorf("set udp deadline failed: %w", err)
	}
	if _, err := conn.Write([]byte(message)); err != nil {
		return "", fmt.Errorf("send udp packet failed: %w", err)
	}

	buf := make([]byte, defaultReadSize)
	n, err := conn.Read(buf)
	if err != nil {
		return "", fmt.Errorf("read udp response failed: %w", err)
	}
	return strings.TrimSpace(string(buf[:n])), nil
}

func parseSimpleStatus(reply string) error {
	cmd, fields, err := protocol.ParseMessage(reply)
	if err != nil {
		return err
	}
	switch cmd {
	case protocol.OK:
		return nil
	case protocol.AuthFail:
		return protocol.ErrAuthFailed
	case protocol.Fail:
		errorText := strings.TrimSpace(fields["error"])
		// In current firmware, token/session invalid often returns plain CLOUD_UART_FAIL.
		if errorText == "" {
			return protocol.ErrAuthFailed
		}
		return fmt.Errorf("%w: %s", protocol.ErrCommandFailed, errorText)
	default:
		return fmt.Errorf("%w: %s", ErrUnexpectedResponse, cmd)
	}
}
