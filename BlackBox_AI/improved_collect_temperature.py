"""
Improved Real Temperature Data Collector (Arduino UNO + MAX6675)

Improvements over collect_temperature.py:
1. Millisecond-resolution ISO-8601 timestamps (timespec="milliseconds").
2. Drains stale buffered serial readings so only fresh measurements are recorded.
3. Maintains approximately one valid reading per second (1.0 s pacing).
4. Logs invalid/unparseable sensor readings to a separate CSV file.
5. Preserves suspicious measurements (e.g., sudden jumps >= 2.0 °C) with a
   quality_flag instead of silently deleting them.
6. Saves data to a new timestamped CSV in data/ without overwriting the original
   real_temperature_data.csv.
"""

import csv
import re
import time
from datetime import datetime
from pathlib import Path

import matplotlib.pyplot as plt
import serial

PORT = "COM12"
BAUD_RATE = 9600
TARGET_INTERVAL_SEC = 1.0
MAX_STEP_JUMP_C = 2.0

DATA_DIR = Path("data")
DATA_DIR.mkdir(parents=True, exist_ok=True)
RUN_STAMP = datetime.now().strftime("%Y%m%d_%H%M%S")
OUTPUT_CSV = DATA_DIR / f"real_temperature_data_{RUN_STAMP}.csv"
INVALID_LOG_CSV = DATA_DIR / f"real_temperature_invalid_{RUN_STAMP}.csv"
GRAPH_PNG = Path("outputs") / f"temperature_graph_{RUN_STAMP}.png"

LINE_PATTERN = re.compile(r"Temperature:\s*(-?\d+(?:\.\d+)?)\s*C")


def drain_stale_serial_lines(arduino: serial.Serial) -> str | None:
    """
    Read and discard any stale buffered lines, returning only the newest
    complete line currently available (or None if buffer was empty).
    """
    latest_line: str | None = None
    while arduino.in_waiting > 0:
        raw = arduino.readline().decode("utf-8", errors="ignore").strip()
        if raw:
            latest_line = raw
    return latest_line


def main() -> None:
    temperatures = []
    last_valid_temp: float | None = None
    last_sample_monotonic = 0.0

    GRAPH_PNG.parent.mkdir(parents=True, exist_ok=True)
    print(f"Connecting to Arduino on {PORT} @ {BAUD_RATE} baud...")
    arduino = None

    try:
        arduino = serial.Serial(PORT, BAUD_RATE, timeout=2)
        # Wait for Arduino auto-reset and flush startup serial buffer
        time.sleep(2.5)
        arduino.reset_input_buffer()

        print("Connected! Collecting ~1 reading/sec. Press CTRL+C to stop.\n")
        with (
            open(OUTPUT_CSV, "w", newline="", encoding="utf-8") as valid_file,
            open(INVALID_LOG_CSV, "w", newline="", encoding="utf-8") as invalid_file,
        ):
            valid_writer = csv.writer(valid_file)
            invalid_writer = csv.writer(invalid_file)

            valid_writer.writerow(["timestamp", "temperature_c", "quality_flag"])
            invalid_writer.writerow(["timestamp", "raw_line", "parsed_value", "reason"])

            while True:
                now_mono = time.monotonic()
                if now_mono - last_sample_monotonic < TARGET_INTERVAL_SEC:
                    time.sleep(0.05)
                    continue

                # Drain any stale backlog first; otherwise block for one fresh line
                line = drain_stale_serial_lines(arduino)
                if line is None:
                    line = arduino.readline().decode("utf-8", errors="ignore").strip()

                timestamp = datetime.now().isoformat(timespec="milliseconds")
                if not line:
                    continue

                match = LINE_PATTERN.search(line)
                if not match:
                    invalid_writer.writerow([timestamp, line, "", "unparseable_serial_line"])
                    invalid_file.flush()
                    continue

                temp = float(match.group(1))
                if temp <= 0.0 or temp > 1000.0:
                    # Log invalid sensor reading separately instead of silently dropping
                    invalid_writer.writerow([timestamp, line, temp, "out_of_valid_range"])
                    invalid_file.flush()
                    print(f"{timestamp} | INVALID logged: {temp:.2f} °C")
                    continue

                # Flag suspicious sudden jumps without silently deleting the measurement
                quality_flag = "OK"
                if last_valid_temp is not None and abs(temp - last_valid_temp) >= MAX_STEP_JUMP_C:
                    quality_flag = f"SUSPICIOUS_JUMP_DELTA_{temp - last_valid_temp:+.2f}C"

                valid_writer.writerow([timestamp, temp, quality_flag])
                valid_file.flush()

                last_valid_temp = temp
                last_sample_monotonic = now_mono
                temperatures.append(temp)
                print(f"{timestamp} | {temp:.2f} °C | {quality_flag}")

    except KeyboardInterrupt:
        print("\nData collection stopped by user.")
    except serial.SerialException as exc:
        print(f"\nSerial connection error: {exc}")
    finally:
        if arduino is not None and arduino.is_open:
            arduino.close()

        print(f"\nValid CSV saved:   {OUTPUT_CSV}")
        print(f"Invalid log saved: {INVALID_LOG_CSV}")

        if temperatures:
            plt.figure(figsize=(11, 5))
            plt.plot(range(len(temperatures)), temperatures, marker=".", linewidth=1)
            plt.title("Real Temperature Sensor Readings (Improved Collector)")
            plt.xlabel("Sample Index (~1 Hz)")
            plt.ylabel("Temperature (°C)")
            plt.grid(True, alpha=0.3)
            plt.tight_layout()
            plt.savefig(GRAPH_PNG, dpi=150)
            plt.close()
            print(f"Graph saved:       {GRAPH_PNG}")


if __name__ == "__main__":
    main()
