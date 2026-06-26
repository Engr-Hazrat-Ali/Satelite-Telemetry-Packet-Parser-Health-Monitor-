import socket
import struct
import threading
import tkinter as tk
from tkinter import scrolledtext
from datetime import datetime

PORT = 5005

SYNC0 = 0x1A
SYNC1 = 0xCF
PKT_HK = 0x10
PKT_PAYLOAD = 0x20

MSI_TEMP_RED  = 40
BAT_LOW_MV    = 12000


def crc16_ccitt(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def parse(raw):
    data = list(raw)
    n = len(data)

    if n < 18:
        return None, "dropped: too short"
    if data[0] != SYNC0 or data[1] != SYNC1:
        return None, "dropped: bad sync bytes"
    if data[2] != n:
        return None, "dropped: length field mismatch"

    crc_calc = crc16_ccitt(data[:-2])
    crc_recv = (data[-2] << 8) | data[-1]
    if crc_calc != crc_recv:
        return None, f"dropped: CRC {crc_calc:04X} != {crc_recv:04X}"

    pkt = {
        "type":      data[3],
        "sat_id":    (data[4] << 8) | data[5],
        "timestamp": (data[6] << 24) | (data[7] << 16) | (data[8] << 8) | data[9],
    }

    if pkt["type"] == PKT_HK:
        voltage  = (data[10] << 8) | data[11]
        bat_temp = data[12] if data[12] < 128 else data[12] - 256
        msi_temp = data[13]
        ssr_mb   = (data[14] << 24) | (data[15] << 16) | (data[16] << 8) | data[17]

        pkt.update({
            "voltage":  voltage,
            "bat_temp": bat_temp,
            "msi_temp": msi_temp,
            "ssr_used": ssr_mb,
        })

        if msi_temp > MSI_TEMP_RED:
            pkt["status"] = "RED ALERT: MSI Temp High"
        elif voltage < BAT_LOW_MV:
            pkt["status"] = "YELLOW ALERT: Low Voltage"
        else:
            pkt["status"] = "GREEN: System Normal"

    elif pkt["type"] == PKT_PAYLOAD:
        pkt["status"] = "INFO: Payload Data Packet"
    else:
        pkt["status"] = "INFO: Unknown Packet Type"

    return pkt, None


class TelemetryGUI:
    def __init__(self, root):
        self.root = root
        root.title("Satellite Telemetry Monitor")
        root.configure(bg="#1e1e2e")
        root.geometry("700x600")

        tk.Label(root, text="  Satellite Telemetry Monitor",
                 font=("Consolas", 16, "bold"),
                 bg="#1e1e2e", fg="#cdd6f4").pack(pady=10)

        self.status_var = tk.StringVar(value="waiting for packets...")
        self.status_lbl = tk.Label(root, textvariable=self.status_var,
                                   font=("Consolas", 13, "bold"),
                                   bg="#313244", fg="white",
                                   relief="flat", pady=8)
        self.status_lbl.pack(fill=tk.X, padx=15)

        frm = tk.Frame(root, bg="#1e1e2e")
        frm.pack(fill=tk.X, padx=15, pady=10)

        self.vars = {}
        rows = [
            ("Satellite ID",  "sat_id",   ""),
            ("Timestamp",     "timestamp","s"),
            ("Voltage",       "voltage",  "mV"),
            ("Battery Temp",  "bat_temp", "C"),
            ("MSI Temp",      "msi_temp", "C"),
            ("SSR Used",      "ssr_used", "MB"),
        ]
        for i, (label, key, unit) in enumerate(rows):
            tk.Label(frm, text=label + ":", font=("Consolas", 11),
                     bg="#1e1e2e", fg="#a6adc8", anchor="w").grid(
                     row=i, column=0, sticky="w", pady=2, padx=5)
            v = tk.StringVar(value="--")
            tk.Label(frm, textvariable=v, font=("Consolas", 11, "bold"),
                     bg="#1e1e2e", fg="#cdd6f4", anchor="w").grid(
                     row=i, column=1, sticky="w", padx=10)
            if unit:
                tk.Label(frm, text=unit, font=("Consolas", 11),
                         bg="#1e1e2e", fg="#6c7086").grid(row=i, column=2, sticky="w")
            self.vars[key] = v

        tk.Label(root, text="Packet Log", font=("Consolas", 11, "bold"),
                 bg="#1e1e2e", fg="#a6adc8").pack(anchor="w", padx=15)

        self.log = scrolledtext.ScrolledText(root, height=14,
                                             font=("Consolas", 9),
                                             bg="#181825", fg="#cdd6f4",
                                             insertbackground="white",
                                             relief="flat")
        self.log.pack(fill=tk.BOTH, expand=True, padx=15, pady=(0, 15))
        self.log.tag_config("red",    foreground="#f38ba8")
        self.log.tag_config("yellow", foreground="#f9e2af")
        self.log.tag_config("green",  foreground="#a6e3a1")
        self.log.tag_config("info",   foreground="#89b4fa")
        self.log.tag_config("err",    foreground="#6c7086")

        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("", PORT))
        self.sock.settimeout(1.0)
        threading.Thread(target=self._rx_loop, daemon=True).start()

    def _rx_loop(self):
        while True:
            try:
                raw, addr = self.sock.recvfrom(1024)
                pkt, err = parse(raw)
                self.root.after(0, self._update, pkt, err, raw)
            except socket.timeout:
                pass

    def _update(self, pkt, err, raw):
        ts  = datetime.now().strftime("%H:%M:%S")
        hex_str = " ".join(f"{b:02X}" for b in raw)

        if err:
            self.log.insert(tk.END, f"[{ts}] {err}\n  {hex_str}\n", "err")
            self.status_var.set(err)
            self.status_lbl.config(bg="#45475a")
            self.log.see(tk.END)
            return

        status = pkt.get("status", "")
        self.vars["sat_id"].set(str(pkt.get("sat_id", "--")))
        self.vars["timestamp"].set(str(pkt.get("timestamp", "--")))
        self.vars["voltage"].set(str(pkt.get("voltage", "--")))
        self.vars["bat_temp"].set(str(pkt.get("bat_temp", "--")))
        self.vars["msi_temp"].set(str(pkt.get("msi_temp", "--")))
        self.vars["ssr_used"].set(str(pkt.get("ssr_used", "--")))

        if "RED" in status:
            tag, bg = "red", "#5c1e2e"
        elif "YELLOW" in status:
            tag, bg = "yellow", "#4a3b1e"
        else:
            tag, bg = "green", "#1e3a2e"

        self.status_var.set(status)
        self.status_lbl.config(bg=bg)
        self.log.insert(tk.END, f"[{ts}] {status}\n  {hex_str}\n", tag)
        self.log.see(tk.END)


if __name__ == "__main__":
    root = tk.Tk()
    app = TelemetryGUI(root)
    root.mainloop()