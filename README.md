# Geant4 Project 5: Lead vs Concrete Shielding

This project compares the narrow-beam transmission of 1.25 MeV gamma rays through lead and concrete shields. The energy represents a simplified Co-60 gamma source.

## Project targets

- Compare `G4_Pb` and `G4_CONCRETE` over shield thicknesses from 1 cm to 10 cm.
- Calculate uncollided primary-gamma transmission.
- Plot transmission against shield thickness and areal density.
- Estimate the thickness that reduces transmission to 50% by interpolation between scan points.
- View the geometry and particle tracks, or display the data plots in Geant4.

Transmission is defined as the fraction of primary gamma rays that reach the scoring plane moving forward without losing energy. This is the narrow-beam, uncollided transmission used for attenuation comparisons.

## Requirements

- Geant4 11.4 or compatible, including the ToolsSG visualization driver for the in-Geant4 plots.
- CMake and a C++17 compiler.
- Python 3 for the scan script; it uses only the Python standard library.

The commands below use the existing Geant4 install at `~/geant4/install`. Change that path if Geant4 is installed elsewhere.

## Build

From Ubuntu/WSL:

```bash
cd ~/Geant4_Project5
source ~/geant4/install/bin/geant4.sh
cmake -S . -B build -DGeant4_DIR="$HOME/geant4/install/lib/cmake/Geant4"
cmake --build build --target Project5 Project5Plot VisTest -j2
```

## Run one simulation

```bash
./build/Project5 G4_Pb 5 10000
```

Use `G4_Pb` or `G4_CONCRETE`, followed by shield thickness in cm and the number of events. Results are printed to the terminal and appended to `results.csv`.

To view the shield and gamma tracks in Geant4:

```bash
./build/Project5 --vis G4_Pb 5 1000
```

Replace `G4_Pb` with `G4_CONCRETE` to view the concrete shield.

## Scan both materials and generate the data plots

```bash
python3 scripts/run_sweep.py --events 10000
```

The default scan simulates 1–10 cm in 1 cm steps for both materials. It writes the CSV, SVG plots, and a summary under `results/project5_sweep/`. The summary includes the estimated 50% transmission thickness for each material.

To refine a region of the scan, increase the event count and reduce the thickness step. For example:

```bash
python3 scripts/run_sweep.py --min-cm 3 --max-cm 8 --step-cm 0.25 --events 100000
```

## Export a Geant4 geometry and track image

Create a high-resolution PNG from Geant4 itself (the shield and simulated gamma tracks, not a data plot):

```bash
./build/Project5 --image results/project5_sweep/shield_geometry.png G4_Pb 5 1000
```

Use `G4_CONCRETE` in place of `G4_Pb` to render the concrete shield. Change `5` to the shield thickness in cm and `1000` to the number of events. The image is saved at 1600 x 1200 pixels with a white background.

## Display the plots in Geant4

After generating the scan:

```bash
./build/Project5Plot
```

The Geant4 plot window shows four panels: transmission against thickness and areal density for lead and concrete.

To export the Geant4 plot window to a vector PDF while opening it:

```bash
./build/Project5Plot results/project5_sweep/transmission_vs_thickness.csv results/project5_sweep/project5_plots.pdf
```

## Example outputs

The repository includes a Geant4-rendered lead shield image (5 cm, 1,000 simulated events) and the generated transmission plots.

![Geant4 shield geometry and gamma tracks](results/project5_sweep/shield_geometry.png)

- [Open the transmission plot (SVG)](results/project5_sweep/transmission_vs_thickness.svg)
- [Download the Geant4 plot PDF](results/project5_sweep/project5_plots.pdf)

## Project files

- `main.cc` - Geant4 shield geometry, 1.25 MeV gamma source, and transmission scoring.
- `Project5Plot.cc` - loads scan data into Geant4 histograms and displays the four plots.
- `scripts/run_sweep.py` - runs both materials over the thickness scan and creates CSV/SVG outputs.
- `vis_test.cc` - standalone visualization test.
