#!/usr/bin/env bash
# Installation check on the calendar CDC interface, independent of MCUmgr.
set -euo pipefail
cd "$(dirname "$0")/.."
export CAL_PORT=${CAL_PORT:-/dev/serial/by-id/usb-Zephyr_Project_STM32H743II_Calendar_37333633303351140047002F-if00}
.venv/bin/python - "${1:-GET}" <<'PY'
from datetime import datetime
import os
import sys
import time
import serial

with serial.Serial(os.environ['CAL_PORT'], 115200, timeout=3, write_timeout=3) as port:
    time.sleep(0.15)
    port.reset_input_buffer()
    def send(cmd):
        port.write((cmd + '\n').encode('utf-8'))
        response = port.readline().decode('utf-8').strip()
        if not response.startswith('OK'):
            sys.exit(response or 'No reply from calendar. Check CAL_PORT (if00).')
        print(response)
    if sys.argv[1] == 'sync':
        send(datetime.now().strftime('SET %Y-%m-%d %H:%M:%S'))
        send('GET')
    else:
        send(sys.argv[1])
PY
