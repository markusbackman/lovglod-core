#pragma once
#include <Arduino.h>

// Läser en HTTP-kropp åt ArduinoJson och väntar in det som inte kommit än.
//
// Strömmen går inte att ge ArduinoJson direkt på kärna 3. Där svarar
// NetworkClientSecure::read() -1 när inget finns att läsa just nu, och
// NetworkClient::readBytes() tar -1 för ett fel och slutar genast, utan att
// bry sig om setTimeout(). Ett svar som kommer i flera TLS-poster (över 16 kB)
// klipps då av vid minsta glapp, och ArduinoJson säger IncompleteInput.
//
// size är Content-Length, eller negativt när servern inte angett någon: då är
// kroppen slut när servern stänger.
template <typename Client>
class WaitReader {
public:
    WaitReader(Client &client, int size, uint32_t timeoutMs)
        : _client(client), _left(size), _timeoutMs(timeoutMs) {}

    int read() {
        if (_pos == _len && !fill()) return -1;
        return _buf[_pos++];
    }

    size_t readBytes(char *out, size_t n) {
        size_t done = 0;
        while (done < n) {
            const int c = read();
            if (c < 0) break;
            out[done++] = (char)c;
        }
        return done;
    }

private:
    bool fill() {
        _pos = _len = 0;
        if (_left == 0) return false;
        const size_t want = _left > 0 && (size_t)_left < sizeof(_buf) ? (size_t)_left : sizeof(_buf);
        const uint32_t t0 = millis();
        while (true) {
            // Fråga om anslutningen före läsningen: det som hann komma innan
            // servern stängde ska med.
            const bool open = _client.connected();
            const int  n    = _client.available() > 0 ? _client.read(_buf, want) : 0;
            if (n > 0) {
                _len = (size_t)n;
                if (_left > 0) _left -= n;
                return true;
            }
            if (!open || millis() - t0 > _timeoutMs) return false;
            delay(2);
        }
    }

    Client  &_client;
    int      _left;
    uint32_t _timeoutMs;
    uint8_t  _buf[256];
    size_t   _pos = 0, _len = 0;
};
