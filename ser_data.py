import os

import serial

_SERIAL_PORT = None


def _get_serial_port(port=None, baudrate=None, timeout=1):
    global _SERIAL_PORT

    if _SERIAL_PORT is None:
        port = port or os.getenv('ABS_SERIAL_PORT', 'COM8')
        baudrate = baudrate or int(os.getenv('ABS_SERIAL_BAUDRATE', '9600'))
        serial_cls = getattr(serial, 'Serial', None)
        if serial_cls is None:
            raise RuntimeError(
                "PySerial is not available. Install the 'pyserial' package so "
                "serial.Serial can be used."
            )

        try:
            _SERIAL_PORT = serial_cls(port, baudrate, timeout=timeout)
        except serial.SerialException as exc:
            raise RuntimeError(
                f"Could not open serial port {port!r}. "
                "If another program is using the port, close it first or set "
                "ABS_SERIAL_PORT to the correct COM port for your device."
            ) from exc

    return _SERIAL_PORT


def read_arduino():
    ser = _get_serial_port()

    while True:
        line = ser.readline().decode(errors='ignore').strip()

        try:
            d, s, a = map(float, line.split(","))
            print("Received:", d, s, a)
            return [d, s, a]
        except ValueError:
            continue