# bringup

Arduino sketch for the first power-up. Select "ESP32S3 Dev Module", flash over the
CH340C port, open the serial monitor at 115200.

Expected output:

```
WHO_AM_I = 0x47 (ok)
btn=0  acc[g]   0.00   0.00   1.00  gyro[dps]     0.2    -0.1     0.0
```

Flat on the bench Z should sit around +1 g. Pressing BOOT shows btn=1.
