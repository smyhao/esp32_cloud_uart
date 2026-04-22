package terminal

import (
	"errors"
	"fmt"
	"io"
	"net"
	"strconv"
	"sync"
	"time"
)

const readBufferSize = 4096

type DataHandler func(data []byte)
type CloseHandler func(err error)

type Client struct {
	mu           sync.RWMutex
	conn         net.Conn
	onData       DataHandler
	onClose      CloseHandler
	readDone     chan struct{}
	connectingTo string
}

func NewClient() *Client {
	return &Client{
		readDone: make(chan struct{}),
	}
}

func (c *Client) Connect(deviceIP string, port int, onData DataHandler, onClose CloseHandler) error {
	c.mu.Lock()
	defer c.mu.Unlock()

	if c.conn != nil {
		return errors.New("terminal is already connected")
	}

	address := net.JoinHostPort(deviceIP, strconv.Itoa(port))
	conn, err := net.DialTimeout("tcp", address, 3*time.Second)
	if err != nil {
		return fmt.Errorf("connect terminal failed: %w", err)
	}

	c.conn = conn
	c.onData = onData
	c.onClose = onClose
	c.connectingTo = address
	c.readDone = make(chan struct{})
	go c.readLoop(conn, c.readDone)
	return nil
}

func (c *Client) Disconnect() error {
	c.mu.Lock()
	conn := c.conn
	done := c.readDone
	c.conn = nil
	c.connectingTo = ""
	c.mu.Unlock()

	if conn == nil {
		return nil
	}
	_ = conn.Close()
	select {
	case <-done:
	case <-time.After(500 * time.Millisecond):
	}
	return nil
}

func (c *Client) Send(data []byte) error {
	c.mu.RLock()
	conn := c.conn
	c.mu.RUnlock()

	if conn == nil {
		return errors.New("terminal is not connected")
	}
	if len(data) == 0 {
		return nil
	}

	if _, err := conn.Write(data); err != nil {
		return fmt.Errorf("write terminal data failed: %w", err)
	}
	return nil
}

func (c *Client) IsConnected() bool {
	c.mu.RLock()
	defer c.mu.RUnlock()
	return c.conn != nil
}

func (c *Client) readLoop(conn net.Conn, done chan struct{}) {
	defer close(done)
	buffer := make([]byte, readBufferSize)
	for {
		n, err := conn.Read(buffer)
		if err != nil {
			if !errors.Is(err, io.EOF) && c.onClose != nil {
				c.onClose(err)
			}
			return
		}
		if n > 0 && c.onData != nil {
			payload := make([]byte, n)
			copy(payload, buffer[:n])
			c.onData(payload)
		}
	}
}
