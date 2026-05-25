#!/usr/bin/env python3
"""
============================================================================
Debug & Visualisasi: STM32_01_Task_Create_Basic (RTOS Task Modified)
============================================================================

Parser serial output dan visualisasi data dari program FreeRTOS Task Basic.
Menampilkan grafik real-time:
  1. LED Toggle Count & State Timeline
  2. DHT22 Temperature Timeline
  3. DHT22 Humidity Timeline
  4. Combined Task Activity

Format data yang di-parse:
  [LED]<timestamp_ms>,<state>,<counter>,<core>
  [DHT22]<temperature>,<humidity>,<counter>

Usage:
  python debug_task_basic.py --port /dev/ttyUSB0
  python debug_task_basic.py --file output.log
  python debug_task_basic.py --demo

============================================================================
"""

import sys
import argparse
import time
import re
from collections import defaultdict
from datetime import datetime

try:
    import matplotlib
    matplotlib.use('TkAgg')
    import matplotlib.pyplot as plt
    import matplotlib.animation as animation
    from matplotlib.gridspec import GridSpec
    HAS_MATPLOTLIB = True
except ImportError:
    HAS_MATPLOTLIB = False
    print("[WARN] matplotlib tidak ditemukan. Install: pip install matplotlib")

try:
    import serial
    HAS_SERIAL = True
except ImportError:
    HAS_SERIAL = False
    print("[WARN] pyserial tidak ditemukan. Install: pip install pyserial")


class TaskBasicParser:
    """Parser untuk data serial dari program Task Create Basic (Modified)"""

    def __init__(self):
        # Data storage untuk LED Task
        self.led_data = {
            'timestamps': [],      # Waktu dalam ms
            'states': [],          # 0 atau 1
            'counters': [],        # Toggle count
            'cores': []            # Core number (always 0 untuk STM32F103)
        }
        
        # Data storage untuk DHT22 Task
        self.dht22_data = {
            'timestamps': [],      # Time point (index * sample_rate)
            'temperatures': [],    # Suhu dalam °C
            'humidities': [],      # Humidity dalam %
            'counters': []         # Read count
        }
        
        self.raw_lines = []
        self.start_time = time.time()
        self.sample_count_led = 0
        self.sample_count_dht22 = 0

        # Regex patterns untuk parsing format baru
        self.re_led = re.compile(
            r'\[LED\](\d+),(\d+),(\d+),(\d+)'
        )
        self.re_dht22 = re.compile(
            r'\[DHT22\]([\d.]+),([\d.]+),(\d+)'
        )

    def parse_line(self, line):
        """Parse satu baris output serial"""
        line = line.strip()
        if not line:
            return

        self.raw_lines.append(line)

        # Parse LED data: [LED]<timestamp>,<state>,<counter>,<core>
        m = self.re_led.match(line)
        if m:
            timestamp = int(m.group(1))
            state = int(m.group(2))
            counter = int(m.group(3))
            core = int(m.group(4))

            self.led_data['timestamps'].append(timestamp)
            self.led_data['states'].append(state)
            self.led_data['counters'].append(counter)
            self.led_data['cores'].append(core)
            self.sample_count_led += 1
            return

        # Parse DHT22 data: [DHT22]<temp>,<humidity>,<counter>
        m = self.re_dht22.match(line)
        if m:
            temperature = float(m.group(1))
            humidity = float(m.group(2))
            counter = int(m.group(3))

            self.dht22_data['temperatures'].append(temperature)
            self.dht22_data['humidities'].append(humidity)
            self.dht22_data['counters'].append(counter)
            # Untuk DHT22, gunakan counter sebagai time index
            self.dht22_data['timestamps'].append(counter * 2000)  # 2 detik per sample
            self.sample_count_dht22 += 1
            return

    def get_summary(self):
        """Dapatkan ringkasan data yang terkumpul"""
        summary = []
        summary.append("=" * 70)
        summary.append("  RINGKASAN DATA - Task Create Basic (RTOS Modified)")
        summary.append("=" * 70)

        # LED Task Summary
        if self.led_data['counters']:
            summary.append(f"\n  Task LED:")
            summary.append(f"    Total Toggle  : {self.led_data['counters'][-1]}")
            summary.append(f"    Current State : {self.led_data['states'][-1]} " +
                          f"({'ON' if self.led_data['states'][-1] else 'OFF'})")
            summary.append(f"    Timestamp     : {self.led_data['timestamps'][-1]} ms")
            summary.append(f"    Core          : {self.led_data['cores'][-1]}")
            summary.append(f"    Data points   : {len(self.led_data['timestamps'])}")
            
            # Calculate average period
            if len(self.led_data['timestamps']) > 1:
                periods = []
                for i in range(1, len(self.led_data['timestamps'])):
                    period = self.led_data['timestamps'][i] - self.led_data['timestamps'][i-1]
                    periods.append(period)
                avg_period = sum(periods) / len(periods)
                summary.append(f"    Avg Period    : {avg_period:.1f} ms")

        # DHT22 Task Summary
        if self.dht22_data['counters']:
            summary.append(f"\n  Task DHT22:")
            summary.append(f"    Total Reads   : {self.dht22_data['counters'][-1]}")
            summary.append(f"    Current Temp  : {self.dht22_data['temperatures'][-1]:.2f} °C")
            summary.append(f"    Current Humidity : {self.dht22_data['humidities'][-1]:.2f} %")
            
            if len(self.dht22_data['temperatures']) > 1:
                min_temp = min(self.dht22_data['temperatures'])
                max_temp = max(self.dht22_data['temperatures'])
                avg_temp = sum(self.dht22_data['temperatures']) / len(self.dht22_data['temperatures'])
                summary.append(f"    Temp Range    : {min_temp:.2f} - {max_temp:.2f} °C")
                summary.append(f"    Avg Temp      : {avg_temp:.2f} °C")
                
                min_hum = min(self.dht22_data['humidities'])
                max_hum = max(self.dht22_data['humidities'])
                avg_hum = sum(self.dht22_data['humidities']) / len(self.dht22_data['humidities'])
                summary.append(f"    Humidity Range: {min_hum:.2f} - {max_hum:.2f} %")
                summary.append(f"    Avg Humidity  : {avg_hum:.2f} %")
            
            summary.append(f"    Data points   : {len(self.dht22_data['timestamps'])}")

        # Overall stats
        summary.append(f"\n  Overall:")
        summary.append(f"    Total lines parsed : {len(self.raw_lines)}")
        summary.append(f"    Elapsed time       : {time.time() - self.start_time:.1f} seconds")

        summary.append("=" * 70)
        return "\n".join(summary)



class TaskBasicVisualizer:
    """Visualisasi real-time data Task Basic (Modified)"""

    def __init__(self, parser):
        self.parser = parser
        self.fig = None
        self.axes = None

    def setup_plot(self):
        """Buat layout figure matplotlib"""
        self.fig = plt.figure(figsize=(14, 10))
        self.fig.suptitle('STM32 FreeRTOS - Task Create Basic Monitor (Modified)',
                          fontsize=14, fontweight='bold')

        gs = GridSpec(2, 2, figure=self.fig, hspace=0.35, wspace=0.3)

        self.ax_led_toggle = self.fig.add_subplot(gs[0, 0])
        self.ax_led_state = self.fig.add_subplot(gs[0, 1])
        self.ax_temp = self.fig.add_subplot(gs[1, 0])
        self.ax_humidity = self.fig.add_subplot(gs[1, 1])

    def update_plot(self, frame=None):
        """Update semua subplot"""
        
        # --- LED Toggle Timeline ---
        self.ax_led_toggle.clear()
        self.ax_led_toggle.set_title('LED Toggle Count Timeline', fontsize=11, fontweight='bold')

        if self.parser.led_data['timestamps']:
            times_sec = [t / 1000.0 for t in self.parser.led_data['timestamps']]
            self.ax_led_toggle.plot(times_sec, self.parser.led_data['counters'],
                                    'b-o', markersize=4, linewidth=2, label='LED Toggle Count')
            self.ax_led_toggle.set_xlabel('Waktu (detik)')
            self.ax_led_toggle.set_ylabel('Toggle Count')
            self.ax_led_toggle.grid(True, alpha=0.3)
            self.ax_led_toggle.legend(fontsize=9)

            # Tambah info
            last_count = self.parser.led_data['counters'][-1]
            last_time = times_sec[-1]
            if last_count > 0 and last_time > 0:
                freq = last_count / last_time
                self.ax_led_toggle.text(0.98, 0.05, f'Freq: {freq:.2f} toggle/s',
                                        transform=self.ax_led_toggle.transAxes,
                                        ha='right', va='bottom', fontsize=9,
                                        bbox=dict(boxstyle='round', facecolor='wheat', alpha=0.5))

        # --- LED State Timeline ---
        self.ax_led_state.clear()
        self.ax_led_state.set_title('LED State Timeline (0=OFF, 1=ON)', fontsize=11, fontweight='bold')

        if self.parser.led_data['timestamps']:
            times_sec = [t / 1000.0 for t in self.parser.led_data['timestamps']]
            self.ax_led_state.plot(times_sec, self.parser.led_data['states'],
                                   'g-s', markersize=4, linewidth=2, label='LED State')
            self.ax_led_state.set_xlabel('Waktu (detik)')
            self.ax_led_state.set_ylabel('State (0/1)')
            self.ax_led_state.set_ylim(-0.5, 1.5)
            self.ax_led_state.set_yticks([0, 1])
            self.ax_led_state.set_yticklabels(['OFF', 'ON'])
            self.ax_led_state.grid(True, alpha=0.3, axis='y')
            self.ax_led_state.legend(fontsize=9)

            # Tambah info current state
            current_state = self.parser.led_data['states'][-1]
            state_text = 'ON' if current_state else 'OFF'
            self.ax_led_state.text(0.98, 0.05, f'Current: {state_text}',
                                   transform=self.ax_led_state.transAxes,
                                   ha='right', va='bottom', fontsize=9,
                                   bbox=dict(boxstyle='round', facecolor='lightgreen', alpha=0.7))

        # --- DHT22 Temperature Timeline ---
        self.ax_temp.clear()
        self.ax_temp.set_title('DHT22 Temperature Timeline', fontsize=11, fontweight='bold')

        if self.parser.dht22_data['timestamps']:
            times_sec = [t / 1000.0 for t in self.parser.dht22_data['timestamps']]
            self.ax_temp.plot(times_sec, self.parser.dht22_data['temperatures'],
                              'r-o', markersize=4, linewidth=2, label='Temperature')
            
            # Add reference lines
            if self.parser.dht22_data['temperatures']:
                min_temp = min(self.parser.dht22_data['temperatures'])
                max_temp = max(self.parser.dht22_data['temperatures'])
                avg_temp = sum(self.parser.dht22_data['temperatures']) / len(self.parser.dht22_data['temperatures'])
                
                self.ax_temp.axhline(y=avg_temp, color='red', linestyle='--', alpha=0.5, label=f'Avg: {avg_temp:.1f}°C')
                self.ax_temp.fill_between(times_sec, min_temp, max_temp, alpha=0.1, color='red')
            
            self.ax_temp.set_xlabel('Waktu (detik)')
            self.ax_temp.set_ylabel('Temperature (°C)')
            self.ax_temp.grid(True, alpha=0.3)
            self.ax_temp.legend(fontsize=8)

        # --- DHT22 Humidity Timeline ---
        self.ax_humidity.clear()
        self.ax_humidity.set_title('DHT22 Humidity Timeline', fontsize=11, fontweight='bold')

        if self.parser.dht22_data['timestamps']:
            times_sec = [t / 1000.0 for t in self.parser.dht22_data['timestamps']]
            self.ax_humidity.plot(times_sec, self.parser.dht22_data['humidities'],
                                  'c-s', markersize=4, linewidth=2, label='Humidity')
            
            # Add reference lines
            if self.parser.dht22_data['humidities']:
                min_hum = min(self.parser.dht22_data['humidities'])
                max_hum = max(self.parser.dht22_data['humidities'])
                avg_hum = sum(self.parser.dht22_data['humidities']) / len(self.parser.dht22_data['humidities'])
                
                self.ax_humidity.axhline(y=avg_hum, color='cyan', linestyle='--', alpha=0.5, label=f'Avg: {avg_hum:.1f}%')
                self.ax_humidity.fill_between(times_sec, min_hum, max_hum, alpha=0.1, color='cyan')
            
            self.ax_humidity.set_xlabel('Waktu (detik)')
            self.ax_humidity.set_ylabel('Humidity (%)')
            self.ax_humidity.set_ylim(30, 90)
            self.ax_humidity.grid(True, alpha=0.3)
            self.ax_humidity.legend(fontsize=8)

        self.fig.canvas.draw_idle()

    def show(self):
        """Tampilkan plot"""
        self.setup_plot()
        self.update_plot()
        plt.tight_layout()
        plt.show()


def generate_demo_data(parser):
    """Generate data demo untuk testing tanpa hardware"""
    import random
    import math
    random.seed(42)

    print("  Generating demo data...")

    # Simulasi untuk 30 detik dengan sampel setiap 1 detik
    for i in range(30):
        timestamp = i * 1000  # ms

        # LED data: toggle setiap 1 detik, state bergantian
        led_toggle = (i + 1)
        led_state = (i + 1) % 2  # Alternating 0, 1, 0, 1, ...
        parser.parse_line(
            f"[LED]{timestamp},{led_state},{led_toggle},0"
        )

        # DHT22 data: hanya setiap 2 detik (2 sample)
        if i % 2 == 0:
            # Simulasi sinusoidal temperature: 20-30°C
            temp = 25 + 5 * math.sin(i * math.pi / 15) + random.uniform(-0.5, 0.5)
            # Simulasi sinusoidal humidity: 40-80%
            humidity = 60 + 20 * math.cos(i * math.pi / 15) + random.uniform(-1, 1)
            dht_counter = (i // 2) + 1
            
            parser.parse_line(
                f"[DHT22]{temp:.2f},{humidity:.2f},{dht_counter}"
            )

    print(f"  Generated {len(parser.raw_lines)} data points")
    print(f"  - LED samples: {parser.sample_count_led}")
    print(f"  - DHT22 samples: {parser.sample_count_dht22}")


def read_serial(port, baudrate, parser, visualizer=None):
    """Baca data dari serial port"""
    if not HAS_SERIAL:
        print("[ERROR] pyserial diperlukan. Install: pip install pyserial")
        return

    print(f"  Menghubungkan ke {port} @ {baudrate} baud...")

    try:
        ser = serial.Serial(port, baudrate, timeout=1)
        print(f"  ✓ Terhubung! Tekan Ctrl+C untuk berhenti.\n")
        print(f"  Format yang diterima:")
        print(f"    [LED]<timestamp>,<state>,<counter>,<core>")
        print(f"    [DHT22]<temp>,<humidity>,<counter>\n")

        line_count = 0
        while True:
            if ser.in_waiting:
                line = ser.readline().decode('utf-8', errors='replace').strip()
                if line:
                    print(f"  >> {line}")
                    parser.parse_line(line)
                    line_count += 1

                    if visualizer and line_count % 5 == 0:
                        visualizer.update_plot()

    except KeyboardInterrupt:
        print("\n\n  ✓ Dihentikan oleh user.")
    except serial.SerialException as e:
        print(f"[ERROR] Serial error: {e}")
    finally:
        if 'ser' in locals():
            ser.close()
            print("  Serial port ditutup.")


def read_file(filepath, parser):
    """Baca data dari file log"""
    print(f"  Membaca file: {filepath}")

    try:
        with open(filepath, 'r') as f:
            line_count = 0
            for line in f:
                parser.parse_line(line)
                line_count += 1

        print(f"  Selesai membaca {line_count} baris")
        data_count = len(parser.led_data['timestamps']) + len(parser.dht22_data['timestamps'])
        print(f"  Data points: {data_count}")

    except FileNotFoundError:
        print(f"[ERROR] File tidak ditemukan: {filepath}")
        sys.exit(1)


def main():
    """Entry point utama"""
    arg_parser = argparse.ArgumentParser(
        description='Debug & Visualisasi STM32 FreeRTOS Task Basic (Modified)',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Contoh penggunaan:
  %(prog)s --port /dev/ttyUSB0           # Serial monitor real-time
  %(prog)s --port COM3 --baud 115200     # Windows serial
  %(prog)s --file output.log             # Parse file log
  %(prog)s --demo                        # Mode demo (tanpa hardware)
  %(prog)s --demo --no-plot              # Demo tanpa grafik

Format data yang di-parse:
  [LED]<timestamp_ms>,<state>,<counter>,<core>
  [DHT22]<temperature>,<humidity>,<counter>
        """
    )

    arg_parser.add_argument('--port', type=str, help='Serial port (misal /dev/ttyUSB0 atau COM3)')
    arg_parser.add_argument('--baud', type=int, default=115200, help='Baudrate (default: 115200)')
    arg_parser.add_argument('--file', type=str, help='File log untuk di-parse')
    arg_parser.add_argument('--demo', action='store_true', help='Mode demo dengan data simulasi')
    arg_parser.add_argument('--no-plot', action='store_true', help='Tanpa visualisasi grafik')

    args = arg_parser.parse_args()

    # Header
    print()
    print("=" * 70)
    print("  STM32 FreeRTOS - Task Create Basic (Modified) - Debug Tool")
    print(f"  Waktu: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}")
    print("=" * 70)
    print()

    parser = TaskBasicParser()
    visualizer = None

    if not args.no_plot and HAS_MATPLOTLIB:
        visualizer = TaskBasicVisualizer(parser)

    if args.demo:
        generate_demo_data(parser)
        print()
        print(parser.get_summary())

        if visualizer:
            visualizer.show()

    elif args.file:
        read_file(args.file, parser)
        print()
        print(parser.get_summary())

        if visualizer:
            visualizer.show()

    elif args.port:
        if visualizer:
            visualizer.setup_plot()

        read_serial(args.port, args.baud, parser, visualizer)
        print()
        print(parser.get_summary())

        if visualizer:
            visualizer.show()

    else:
        print("  Gunakan --port, --file, atau --demo")
        print("  Jalankan --help untuk bantuan lengkap")
        print()
        print("  Menjalankan mode demo...")
        print()
        generate_demo_data(parser)
        print()
        print(parser.get_summary())

        if visualizer:
            visualizer.show()


if __name__ == '__main__':
    main()
