
import serial
import csv
import re
import time
from datetime import datetime
import matplotlib.pyplot as plt

# Arduino settings
PORT = "COM12"
BAUD_RATE = 9600

# Output files
FILE_NAME = "real_temperature_data.csv"
GRAPH_NAME = "temperature_graph.png"

temperatures = []
timestamps = []

print("Connecting to Arduino...")

try:
    arduino = serial.Serial(PORT, BAUD_RATE, timeout=2)

    # Allow Arduino to restart after serial connection
    time.sleep(2)
    arduino.reset_input_buffer()

    print("Connected!")
    print("Collecting temperature data...")
    print("Press CTRL + C to stop.\n")

    with open(FILE_NAME, "w", newline="") as file:

        writer = csv.writer(file)
        writer.writerow(["timestamp", "temperature_c"])

        while True:
            line = arduino.readline().decode(
                "utf-8", errors="ignore"
            ).strip()

            match = re.search(
                r"Temperature:\s*(-?\d+(?:\.\d+)?)\s*C",
                line
            )

            if not match:
                continue

            temp = float(match.group(1))

            # Skip invalid readings
            if temp <= 0:
                print("Invalid reading skipped:", temp)
                continue

            timestamp = datetime.now().isoformat(
                timespec="seconds"
            )

            # Save data
            writer.writerow([timestamp, temp])
            file.flush()

            temperatures.append(temp)
            timestamps.append(timestamp)

            print(f"{timestamp} | {temp:.2f} °C")

except KeyboardInterrupt:
    print("\nData collection stopped.")

except serial.SerialException as e:
    print("\nSerial connection error:", e)

except Exception as e:
    print("\nUnexpected error:", e)

finally:
    if "arduino" in locals() and arduino.is_open:
        arduino.close()

    print("\nCSV saved:", FILE_NAME)

    if temperatures:
        plt.figure(figsize=(11, 5))

        plt.plot(
            range(len(temperatures)),
            temperatures,
            marker=".",
            linewidth=1
        )

        plt.title("Real Temperature Sensor Readings")
        plt.xlabel("Reading Number")
        plt.ylabel("Temperature (°C)")
        plt.grid(True)

        plt.tight_layout()
        plt.savefig(GRAPH_NAME)

        print("Graph saved:", GRAPH_NAME)
        print("Total valid readings:", len(temperatures))
        print(f"Minimum: {min(temperatures):.2f} °C")
        print(f"Maximum: {max(temperatures):.2f} °C")
        print(
            f"Average: "
            f"{sum(temperatures) / len(temperatures):.2f} °C"
        )

        plt.show()

    else:
        print("No valid temperature readings collected.")
