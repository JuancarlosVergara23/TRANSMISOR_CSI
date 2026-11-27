# transmisor_csi

Firmware del **transmisor** (ESP32-C5) para la captura de CSI device-free.

## Arquitectura

```
 ┌──────────────────────┐   ICMP echo request (100 Hz)   ┌──────────────────────┐
 │ Receptor (ESP32-C5)  │ ─────────────────────────────▶ │ Transmisor (ESP32-C5)│
 │ csi_5ghz / sample_   │                                │ transmisor_csi       │
 │ project: STA + CSI   │ ◀───────────────────────────── │ SoftAP 192.168.4.1   │
 └──────────────────────┘   ICMP echo reply → CSI         └──────────────────────┘
```

- El transmisor es un **SoftAP** con servidor DHCP. lwIP responde los pings sin código adicional.
- El receptor no cambia: se conecta como STA al SoftAP, hace ping al gateway (192.168.4.1)
  y extrae el CSI de cada respuesta, filtrando por el BSSID del transmisor.

## Configuración (`idf.py menuconfig` → "CSI Transmisor Config")

| Opción | Por defecto | Nota |
|---|---|---|
| SSID | `CSI_TX` | Debe coincidir con el SSID del receptor |
| Password | `csi12345` | 8+ caracteres; vacío = red abierta |
| Banda | 5 GHz | 11a/n, 20 MHz. Alternativa: 2.4 GHz (11b/g/n, 20 MHz) |
| Canal | 36 (5 GHz) / 6 (2.4 GHz) | 5 GHz sin DFS: 36-48, 149-165 |
| Máx. estaciones | 1 | Solo el receptor |
| Periodo log | 5 s | Imprime RSSI del receptor |

## Uso

```powershell
. C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1
cd c:\esp_proyectos\transmisor_csi
idf.py menuconfig
idf.py -p COMx flash monitor
```

## Referencias

- espressif/esp-csi — https://github.com/espressif/esp-csi
  - `examples/get-started/csi_send` y `csi_recv`: arquitectura emisor/receptor dedicada
    (allí el emisor transmite por ESP-NOW; aquí se usa ping a un SoftAP).
  - `examples/get-started/csi_recv_router`: CSI a partir de respuestas de ping a un router.
- ESP-IDF v6.1 `examples/wifi/getting_started/softAP`: inicialización del SoftAP.
- ESP-IDF Wi-Fi API (`esp_wifi_set_band_mode`, `esp_wifi_set_protocols`, `esp_wifi_set_bandwidths`):
  https://docs.espressif.com/projects/esp-idf/en/latest/esp32c5/api-reference/network/esp_wifi.html
- Issue CSI 5 GHz en ESP32-C5: https://github.com/espressif/esp-idf/issues/18493
