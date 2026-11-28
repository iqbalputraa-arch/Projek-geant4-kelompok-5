#!/usr/bin/env python3
"""Run the Geant4 Project 5 lead/concrete thickness scan."""

from __future__ import annotations

import argparse
import csv
import math
import subprocess
import tempfile
from pathlib import Path


MATERIALS = ("G4_Pb", "G4_CONCRETE")
CSV_FIELDS = (
    "Material",
    "Thickness_cm",
    "Density_g_cm3",
    "ArealDensity_g_cm2",
    "N0",
    "Ntrans",
    "Transmission",
)


def thickness_values(start: float, end: float, step: float) -> list[float]:
    if start <= 0 or end < start or step <= 0:
        raise ValueError("Thickness range and step must be positive, with max >= min.")
    values = []
    count = int(math.floor((end - start) / step + 1e-9))
    for i in range(count + 1):
        values.append(round(start + i * step, 6))
    if values[-1] < end - 1e-6:
        values.append(round(end, 6))
    return values


def run_point(executable: Path, material: str, thickness: float, events: int) -> dict[str, str]:
    with tempfile.TemporaryDirectory(prefix="geant4-project5-") as temp_dir:
        run = subprocess.run(
            [str(executable), material, f"{thickness:g}", str(events)],
            cwd=temp_dir,
            text=True,
            capture_output=True,
            check=False,
        )
        if run.returncode:
            raise RuntimeError(
                f"Geant4 run failed for {material} at {thickness:g} cm.\n"
                f"stdout:\n{run.stdout}\nstderr:\n{run.stderr}"
            )
        result_file = Path(temp_dir) / "results.csv"
        with result_file.open(newline="", encoding="utf-8") as stream:
            rows = list(csv.DictReader(stream))
        if len(rows) != 1:
            raise RuntimeError(f"Expected one result row from {executable} at {temp_dir}.")
        return rows[0]


def half_value_thickness(rows: list[dict[str, str]]) -> float | None:
    ordered = sorted(rows, key=lambda row: float(row["Thickness_cm"]))
    for left, right in zip(ordered, ordered[1:]):
        t_left = float(left["Transmission"])
        t_right = float(right["Transmission"])
        if t_left >= 0.5 >= t_right and t_left != t_right:
            x_left = float(left["Thickness_cm"])
            x_right = float(right["Thickness_cm"])
            return x_left + (0.5 - t_left) * (x_right - x_left) / (t_right - t_left)
    if ordered and abs(float(ordered[0]["Transmission"]) - 0.5) < 1e-12:
        return float(ordered[0]["Thickness_cm"])
    return None


def svg_plot(series: dict[str, list[dict[str, str]]], x_field: str, x_label: str,
             output_file: Path, title: str, t50: dict[str, float | None] | None = None) -> None:
    width, height = 900, 560
    left, right, top, bottom = 95, 35, 75, 85
    plot_w, plot_h = width - left - right, height - top - bottom
    all_x = [float(row[x_field]) for rows in series.values() for row in rows]
    x_min, x_max = min(all_x), max(all_x)
    if x_min == x_max:
        x_max = x_min + 1
    colors = {"G4_Pb": "#b42318", "G4_CONCRETE": "#175cd3"}

    def px(x: float) -> float:
        return left + (x - x_min) / (x_max - x_min) * plot_w

    def py(y: float) -> float:
        return top + (1 - y) * plot_h

    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="white"/>',
        f'<text x="{width/2}" y="34" text-anchor="middle" font-family="sans-serif" font-size="22" font-weight="bold">{title}</text>',
    ]
    for tick in range(6):
        value = tick / 5
        y = py(value)
        parts.append(f'<line x1="{left}" y1="{y:.1f}" x2="{left+plot_w}" y2="{y:.1f}" stroke="#d0d5dd"/>')
        parts.append(f'<text x="{left-12}" y="{y+5:.1f}" text-anchor="end" font-family="sans-serif" font-size="13">{value:.1f}</text>')
    parts.extend([
        f'<line x1="{left}" y1="{top}" x2="{left}" y2="{top+plot_h}" stroke="#344054" stroke-width="2"/>',
        f'<line x1="{left}" y1="{top+plot_h}" x2="{left+plot_w}" y2="{top+plot_h}" stroke="#344054" stroke-width="2"/>',
        f'<text x="{left+plot_w/2}" y="{height-28}" text-anchor="middle" font-family="sans-serif" font-size="16">{x_label}</text>',
        f'<text x="25" y="{top+plot_h/2}" transform="rotate(-90 25 {top+plot_h/2})" text-anchor="middle" font-family="sans-serif" font-size="16">Transmission fraction</text>',
    ])
    for series_index, (material, rows) in enumerate(series.items()):
        ordered = sorted(rows, key=lambda row: float(row[x_field]))
        points = " ".join(f'{px(float(row[x_field])):.1f},{py(float(row["Transmission"])):.1f}' for row in ordered)
        color = colors.get(material, "#475467")
        parts.append(f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="3"/>')
        for row in ordered:
            x = px(float(row[x_field]))
            y = py(float(row["Transmission"]))
            parts.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4" fill="{color}"/>')
        legend_y = top + 22 + 25 * series_index
        parts.append(f'<line x1="{left+plot_w-180}" y1="{legend_y}" x2="{left+plot_w-150}" y2="{legend_y}" stroke="{color}" stroke-width="3"/>')
        parts.append(f'<text x="{left+plot_w-140}" y="{legend_y+5}" font-family="sans-serif" font-size="14">{material}</text>')
        if x_field == "Thickness_cm" and t50 and t50.get(material) is not None:
            x50 = px(float(t50[material]))
            parts.append(f'<line x1="{x50:.1f}" y1="{py(0.5):.1f}" x2="{x50:.1f}" y2="{top+plot_h}" stroke="{color}" stroke-dasharray="5,5" opacity="0.7"/>')
    parts.append("</svg>")
    output_file.write_text("\n".join(parts), encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", default="build/Project5", help="Path to the compiled Project5 executable")
    parser.add_argument("--events", type=int, default=10000, help="Gamma events per material/thickness point (default: 10000)")
    parser.add_argument("--min-cm", type=float, default=1.0, help="Minimum shield thickness in cm")
    parser.add_argument("--max-cm", type=float, default=10.0, help="Maximum shield thickness in cm")
    parser.add_argument("--step-cm", type=float, default=1.0, help="Thickness interval in cm")
    parser.add_argument("--output", default="results/project5_sweep", help="Output directory for CSV and SVG figures")
    args = parser.parse_args()

    project_root = Path(__file__).resolve().parents[1]
    executable = (project_root / args.exe).resolve()
    if not executable.is_file():
        parser.error(f"Geant4 executable not found: {executable}; build target Project5 first")
    if args.events <= 0:
        parser.error("--events must be greater than zero")
    try:
        thicknesses = thickness_values(args.min_cm, args.max_cm, args.step_cm)
    except ValueError as error:
        parser.error(str(error))

    output_dir = (project_root / args.output).resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    rows_by_material: dict[str, list[dict[str, str]]] = {}
    total = len(MATERIALS) * len(thicknesses)
    point_number = 0
    for material in MATERIALS:
        rows_by_material[material] = []
        for thickness in thicknesses:
            point_number += 1
            print(f"[{point_number}/{total}] {material}, {thickness:g} cm, {args.events} events", flush=True)
            rows_by_material[material].append(run_point(executable, material, thickness, args.events))

    combined = [row for material in MATERIALS for row in rows_by_material[material]]
    csv_path = output_dir / "transmission_vs_thickness.csv"
    with csv_path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=CSV_FIELDS)
        writer.writeheader()
        writer.writerows(combined)

    t50 = {material: half_value_thickness(rows) for material, rows in rows_by_material.items()}
    svg_plot(rows_by_material, "Thickness_cm", "Shield thickness (cm)",
             output_dir / "transmission_vs_thickness.svg", "Project 5: Gamma Transmission vs Shield Thickness", t50)
    svg_plot(rows_by_material, "ArealDensity_g_cm2", "Areal density (g/cm²)",
             output_dir / "transmission_vs_areal_density.svg", "Project 5: Gamma Transmission vs Areal Density")

    summary_path = output_dir / "summary.txt"
    summary_lines = [
        "Geant4 Project 5: Lead vs Concrete Shielding",
        "Gamma energy: 1.25 MeV (representative Co-60 gamma)",
        "Transmission: uncollided primary gamma count / incident gamma count",
        f"Events per material and thickness: {args.events}",
        f"Thickness scan: {args.min_cm:g} to {args.max_cm:g} cm, step {args.step_cm:g} cm",
        "",
        "Estimated thickness for 50% transmission (linear interpolation between scan points):",
    ]
    for material in MATERIALS:
        material_rows = rows_by_material[material]
        density = float(material_rows[0]["Density_g_cm3"])
        value = t50[material]
        if value is None:
            estimate = "not bracketed by this scan"
        else:
            estimate = f"{value:.3f} cm"
        summary_lines.append(f"{material}: density {density:g} g/cm3; T=0.5 thickness {estimate}")
    summary_path.write_text("\n".join(summary_lines) + "\n", encoding="utf-8")

    print(f"\nCSV: {csv_path}")
    print(f"Figure: {output_dir / 'transmission_vs_thickness.svg'}")
    print(f"Figure: {output_dir / 'transmission_vs_areal_density.svg'}")
    print(f"Summary: {summary_path}")
    print("\nEstimated thickness for 50% transmission (linear interpolation between scan points):")
    for material in MATERIALS:
        value = t50[material]
        if value is None:
            print(f"  {material}: not bracketed by this thickness scan; adjust --min-cm/--max-cm")
        else:
            print(f"  {material}: {value:.3f} cm")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
