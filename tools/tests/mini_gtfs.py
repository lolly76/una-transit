#!/usr/bin/env python3
"""Write a small synthetic GTFS feed, for tests and the simulator.

Tram T1 runs Gare -> Hôtel de Ville -> Plage every --every minutes, all day,
every day from 2020 to 2099; every third trip is the variant T1b. The return
trips run Plage -> Gare. No real network's data.

    python3 tools/tests/mini_gtfs.py --out /tmp/mini-gtfs
"""
import argparse
import csv
import os


def write(folder, name, header, rows):
    with open(os.path.join(folder, name), "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(header)
        w.writerows(rows)


def make(folder, every=10):
    os.makedirs(folder, exist_ok=True)
    write(folder, "agency.txt", ["agency_id", "agency_name", "agency_url", "agency_timezone"],
          [["M", "Mini", "https://example.org", "Europe/Paris"]])
    write(folder, "routes.txt", ["route_id", "agency_id", "route_short_name", "route_type", "route_color"],
          [["T1", "M", "T1", "0", "E2001A"], ["T1B", "M", "T1b", "0", "0072BC"]])
    write(folder, "stops.txt", ["stop_id", "stop_name", "stop_lat", "stop_lon"],
          [["G", "Gare", "0", "0"], ["H", "Hôtel de Ville", "0", "0"], ["P", "Plage", "0", "0"]])
    write(folder, "calendar.txt",
          ["service_id", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday",
           "start_date", "end_date"],
          [["ALL", "1", "1", "1", "1", "1", "1", "1", "20200101", "20991231"]])
    trips, times = [], []
    n = 0
    for minute in range(5, 24 * 60, every):
        for direction, stops in ((0, "GHP"), (1, "PHG")):
            n += 1
            route = "T1B" if n % 6 in (1, 2) else "T1"
            trip = f"t{n}"
            trips.append([route, "ALL", trip, direction])
            for i, stop in enumerate(stops):
                t = minute + 4 * i
                times.append([trip, f"{t // 60:02d}:{t % 60:02d}:00", f"{t // 60:02d}:{t % 60:02d}:00", stop, i + 1])
    write(folder, "trips.txt", ["route_id", "service_id", "trip_id", "direction_id"], trips)
    write(folder, "stop_times.txt", ["trip_id", "arrival_time", "departure_time", "stop_id", "stop_sequence"], times)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out", required=True)
    parser.add_argument("--every", type=int, default=10, help="minutes between trips")
    args = parser.parse_args()
    make(args.out, args.every)
