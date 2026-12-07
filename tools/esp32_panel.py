"""Painel web de bancada para o firmware do ESP32-C6 (protocolo da seção 5 do architecture.md).

Sobe um servidor local (só 127.0.0.1) com uma página de botões que manda os comandos pela serial.
Ferramenta de teste do firmware; o cliente oficial do PC fica no scn_calibrator (esp32.py).

Uso:
    python tools/esp32_panel.py                 # acha a XIAO sozinha (VID 303A)
    python tools/esp32_panel.py --port COM9     # porta fixa
    depois abra http://127.0.0.1:8000

Dependência: pyserial (pip install pyserial).
"""

from __future__ import annotations

import argparse
import json
import queue
import threading
import time
import webbrowser
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import serial
from serial.tools import list_ports

ESPRESSIF_VID = 0x303A
CMD_MAX_LEN = 64
BASE_TIMEOUT_S = 3.0
SHOT_S = 1.5
ZOOM_HOME_S = 6.0
PAGE = Path(__file__).with_name("esp32_panel.html")


def command_timeout(cmd: str) -> float:
    """Timeout da resposta: 3 s mais a duração da ação (architecture.md, seção 5)."""
    parts = cmd.strip().upper().split(":")
    if parts[0] == "SHOT":
        return BASE_TIMEOUT_S + SHOT_S
    if parts[0] == "ZOOM" and len(parts) > 1:
        if parts[1] == "HOME":
            return BASE_TIMEOUT_S + ZOOM_HOME_S
        if len(parts) == 3 and parts[2].isdigit():
            return BASE_TIMEOUT_S + int(parts[2]) / 1000
        return BASE_TIMEOUT_S + 0.5
    return BASE_TIMEOUT_S


def find_default_port() -> str | None:
    ports = [p.device for p in list_ports.comports() if p.vid == ESPRESSIF_VID]
    return ports[0] if len(ports) == 1 else None


class Esp32Link:
    """Conexão serial com uma thread leitora; cada comando espera uma linha OK/ERRO."""

    def __init__(self, serial_factory=serial.Serial):
        self._serial_factory = serial_factory
        self._ser = None
        self._reader = None
        self._running = False
        self._cmd_lock = threading.Lock()
        self._replies: queue.Queue[str] = queue.Queue()
        self._log = deque(maxlen=1000)
        self._log_lock = threading.Lock()
        self._seq = 0
        self.port: str | None = None

    # ---- log ----

    def add_log(self, kind: str, text: str) -> None:
        with self._log_lock:
            self._seq += 1
            self._log.append({"n": self._seq, "t": time.strftime("%H:%M:%S"), "kind": kind,
                              "text": text})

    def log_since(self, n: int) -> list[dict]:
        with self._log_lock:
            return [e for e in self._log if e["n"] > n]

    # ---- conexão ----

    @property
    def connected(self) -> bool:
        return self._ser is not None and self._running

    def connect(self, port: str, baudrate: int = 115200) -> None:
        self.close(send_usb_off=False)
        ser = self._serial_factory()
        ser.port = port
        ser.baudrate = baudrate
        ser.timeout = 0.1
        ser.write_timeout = 1.0
        # Na USB-Serial/JTAG do C6, RTS/DTR ligados seguram o chip em reset
        ser.dtr = False
        ser.rts = False
        ser.open()
        self._ser = ser
        self.port = port
        self._running = True
        self.add_log("info", f"conectado em {port}")
        self._reader = threading.Thread(target=self._read_loop, daemon=True)
        self._reader.start()

    def close(self, send_usb_off: bool = True) -> None:
        if self._ser is None:
            return
        if send_usb_off and self._running:
            # Regra de segurança: ao sair, deixa a câmera em modo foto
            try:
                self.send("USB:OFF")
            except Exception:
                pass
        self._running = False
        try:
            self._ser.close()
        except Exception:
            pass
        if self._reader is not None:
            self._reader.join(timeout=1)
        self.add_log("info", f"desconectado de {self.port}")
        self._ser = None
        self._reader = None

    def _read_loop(self) -> None:
        buf = b""
        while self._running:
            try:
                chunk = self._ser.readline()
            except (serial.SerialException, OSError) as exc:
                if self._running:
                    self.add_log("info", f"porta caiu: {exc}")
                self._running = False
                break
            if not chunk:
                continue
            buf += chunk
            if not buf.endswith(b"\n"):
                continue
            line = buf.decode("ascii", errors="replace").strip()
            buf = b""
            if not line:
                continue
            self.add_log("rx", line)
            if line.startswith(("OK", "ERRO")):
                self._replies.put(line)

    # ---- comandos ----

    def send(self, cmd: str) -> dict:
        cmd = cmd.strip()
        if not cmd:
            raise ValueError("comando vazio")
        if len(cmd) > CMD_MAX_LEN:
            raise ValueError(f"comando com mais de {CMD_MAX_LEN} caracteres")
        if not self.connected:
            raise ConnectionError("ESP32 não conectado")
        with self._cmd_lock:
            while not self._replies.empty():  # descarta resposta atrasada de comando anterior
                self._replies.get_nowait()
            t0 = time.monotonic()
            self.add_log("tx", cmd)
            try:
                self._ser.write((cmd + "\n").encode("ascii"))
            except serial.SerialTimeoutException:
                raise TimeoutError("timeout de escrita (chip em reset ou porta errada?)") from None
            timeout = command_timeout(cmd)
            try:
                reply = self._replies.get(timeout=timeout)
            except queue.Empty:
                self.add_log("info", f"sem resposta em {timeout:.1f} s")
                raise TimeoutError(f"sem resposta em {timeout:.1f} s") from None
            elapsed_ms = round((time.monotonic() - t0) * 1000)
            return {"ok": reply.startswith("OK"), "reply": reply, "elapsed_ms": elapsed_ms}


def make_handler(link: Esp32Link):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):  # sem log de cada requisição no terminal
            pass

        def _json(self, code: int, data: dict) -> None:
            body = json.dumps(data).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def _body(self) -> dict:
            n = int(self.headers.get("Content-Length") or 0)
            if n == 0:
                return {}
            return json.loads(self.rfile.read(n).decode("utf-8"))

        def do_GET(self):
            if self.path in ("/", "/index.html"):
                body = PAGE.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
                return
            if self.path.startswith("/api/state"):
                since = 0
                if "since=" in self.path:
                    try:
                        since = int(self.path.split("since=", 1)[1].split("&")[0])
                    except ValueError:
                        since = 0
                ports = [{"device": p.device, "description": p.description,
                          "espressif": p.vid == ESPRESSIF_VID}
                         for p in sorted(list_ports.comports(), key=lambda p: p.device)]
                self._json(200, {"connected": link.connected, "port": link.port,
                                 "ports": ports, "log": link.log_since(since)})
                return
            self._json(404, {"error": "rota desconhecida"})

        def do_POST(self):
            try:
                data = self._body()
                if self.path == "/api/connect":
                    link.connect(data["port"], int(data.get("baudrate", 115200)))
                    self._json(200, {"connected": True, "port": link.port})
                elif self.path == "/api/disconnect":
                    link.close()
                    self._json(200, {"connected": False})
                elif self.path == "/api/cmd":
                    self._json(200, link.send(str(data.get("cmd", ""))))
                else:
                    self._json(404, {"error": "rota desconhecida"})
            except (ValueError, KeyError, ConnectionError, TimeoutError) as exc:
                self._json(400, {"error": str(exc)})
            except (serial.SerialException, OSError) as exc:
                self._json(500, {"error": f"erro na serial: {exc}"})

    return Handler


def main() -> None:
    ap = argparse.ArgumentParser(description="Painel web de bancada do ESP32-C6")
    ap.add_argument("--port", help="porta serial (ex.: COM9); padrão: acha a placa Espressif")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--http-port", type=int, default=8000)
    ap.add_argument("--no-browser", action="store_true", help="não abre o navegador")
    args = ap.parse_args()

    link = Esp32Link()
    port = args.port or find_default_port()
    if port:
        try:
            link.connect(port, args.baud)
            print(f"ESP32 conectado em {port}")
        except serial.SerialException as exc:
            print(f"Não conectou em {port}: {exc}\nEscolha a porta na página.")
            link.add_log("info", f"falha ao conectar em {port}: {exc}")
    else:
        print("Placa não encontrada automaticamente; escolha a porta na página.")

    server = ThreadingHTTPServer(("127.0.0.1", args.http_port), make_handler(link))
    url = f"http://127.0.0.1:{args.http_port}"
    print(f"Painel em {url}  (Ctrl+C para sair; o USB da câmera é desligado ao sair)")
    if not args.no_browser:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        link.close()
        print("Encerrado.")


if __name__ == "__main__":
    main()
