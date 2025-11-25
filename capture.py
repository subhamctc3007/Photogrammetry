import subprocess, time, sys
import serial

SERIAL_PORT = "/dev/ttyACM0"
BAUD_RATE = 115200

def run(cmd):
    print("$", cmd)
    p = subprocess.run(cmd, shell=True, capture_output=True, text=True)
    print(p.stdout)
    if p.stderr:
        print("ERR:", p.stderr, file=sys.stderr)
    return p.returncode

def capture_once():
    # 1) try capture first
    rc = run("gphoto2 --capture-image-and-download --filename z30_%Y%m%d_%H%M%S.jpg")
    if rc == 0:
        print("Captured successfully.")
        return True

    # 2) attempt to stop gvfs processes that commonly block access
    print("Attempting to stop gvfs monitors...")
    run("pkill -f gvfs-gphoto2-volume-monitor || true")
    run("pkill -f gvfsd || true")
    time.sleep(1)

    # 3) retry capture
    rc = run("gphoto2 --capture-image-and-download --filename z30_%Y%m%d_%H%M%S.jpg")
    if rc == 0:
        print("Captured successfully after killing gvfs.")
        return True

    print("Still failing. Try the manual diagnostic steps:")
    print("- run: sudo lsof /dev/bus/usb/<BUS>/<DEV>")
    print("- run: env LANG=C gphoto2 --debug --debug-logfile=my-logfile.txt --summary")
    print("- consider following the udev rules steps in the instructions.")
    return False

def main():
    try:
        ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
    except serial.SerialException as e:
        print(f"Failed to open serial port {SERIAL_PORT}: {e}", file=sys.stderr)
        sys.exit(1)

    # Small delay so Arduino can reset and print "READY"
    time.sleep(2)
    ser.reset_input_buffer()

    # Tell Arduino to start the motors
    ser.write(b"START\n")
    ser.flush()
    print("Sent START to Arduino, listening for 'Click'...")

    try:
        while True:
            line = ser.readline().decode("utf-8", errors="ignore").strip()
            if not line:
                continue

            print(f"Serial: {line}")

            if line == "Click":
                print("Got Click from Arduino → trigger camera")
                capture_once()

            elif line == "Reached Home":
                print("Arduino reports: Reached Home. Stopping.")
                break

    except KeyboardInterrupt:
        print("\nKeyboardInterrupt → sending HOME to Arduino...")
        try:
            ser.write(b"HOME\n")
            ser.flush()
            # optional: give Arduino a moment to read the command
            time.sleep(0.5)
        except serial.SerialException as e:
            print(f"Error sending HOME: {e}", file=sys.stderr)

    finally:
        ser.close()
        print("Serial port closed.")

if __name__ == "__main__":
    main()
