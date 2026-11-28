#include "G4AnalysisManager.hh"
#include "G4Box.hh"
#include "G4LogicalVolume.hh"
#include "G4NistManager.hh"
#include "G4PVPlacement.hh"
#include "G4RunManagerFactory.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"
#include "G4UIExecutive.hh"
#include "G4UImanager.hh"
#include "G4VUserActionInitialization.hh"
#include "G4VUserDetectorConstruction.hh"
#include "G4VUserPrimaryGeneratorAction.hh"
#include "G4VisExecutive.hh"
#include "G4Event.hh"
#include "FTFP_BERT.hh"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct ScanPoint {
    std::string material;
    G4double thicknessCm;
    G4double arealDensity;
    G4double transmission;
};

struct MaterialHistograms {
    G4int thickness;
    G4int arealDensity;
    G4int thicknessHalfLine;
    G4int arealHalfLine;
};

class PlotWorld final : public G4VUserDetectorConstruction {
public:
    G4VPhysicalVolume* Construct() override {
        auto* nist = G4NistManager::Instance();
        auto* vacuum = nist->FindOrBuildMaterial("G4_Galactic");
        auto* solid = new G4Box("PlotWorld", 1.0 * m, 1.0 * m, 1.0 * m);
        auto* logical = new G4LogicalVolume(solid, vacuum, "PlotWorldLogical");
        return new G4PVPlacement(nullptr, G4ThreeVector(), logical,
                                 "PlotWorld", nullptr, false, 0);
    }
};

class EmptyPrimary final : public G4VUserPrimaryGeneratorAction {
public:
    void GeneratePrimaries(G4Event*) override {}
};

class PlotActions final : public G4VUserActionInitialization {
public:
    void Build() const override { SetUserAction(new EmptyPrimary()); }
};

std::vector<ScanPoint> ReadCsv(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open scan CSV: " + path);

    std::string line;
    if (!std::getline(input, line)) throw std::runtime_error("Scan CSV is empty.");

    std::vector<ScanPoint> points;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        std::stringstream row(line);
        std::vector<std::string> cells;
        std::string cell;
        while (std::getline(row, cell, ',')) cells.push_back(cell);
        if (cells.size() < 7) throw std::runtime_error("Invalid CSV row: " + line);

        const auto n0 = std::stod(cells[4]);
        const auto nTrans = std::stod(cells[5]);
        if (n0 <= 0.0) throw std::runtime_error("N0 must be positive in scan CSV.");
        points.push_back({cells[0], std::stod(cells[1]), std::stod(cells[3]), nTrans / n0});
    }
    return points;
}

std::vector<G4double> BinEdges(const std::vector<G4double>& values) {
    if (values.size() < 2) throw std::runtime_error("At least two scan points are required per material.");
    std::vector<G4double> edges(values.size() + 1);
    edges.front() = values.front() - (values[1] - values[0]) / 2.0;
    for (std::size_t i = 1; i < values.size(); ++i) {
        edges[i] = (values[i - 1] + values[i]) / 2.0;
    }
    edges.back() = values.back() + (values.back() - values[values.size() - 2]) / 2.0;
    return edges;
}

G4double HalfTransmissionThickness(std::vector<ScanPoint> points) {
    std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) {
        return a.thicknessCm < b.thicknessCm;
    });
    for (std::size_t i = 1; i < points.size(); ++i) {
        const auto& left = points[i - 1];
        const auto& right = points[i];
        if (left.transmission >= 0.5 && right.transmission <= 0.5 &&
            left.transmission != right.transmission) {
            return left.thicknessCm + (0.5 - left.transmission) *
                (right.thicknessCm - left.thicknessCm) /
                (right.transmission - left.transmission);
        }
    }
    return -1.0;
}

G4int CreateHistogram(G4AnalysisManager* manager, const G4String& name,
                      const G4String& title, const std::vector<G4double>& edges,
                      const G4String& xTitle) {
    const auto id = manager->CreateH1(name, title, edges);
    if (id < 0) throw std::runtime_error("Could not create histogram: " + name);
    manager->SetH1XAxisTitle(id, xTitle);
    manager->SetH1YAxisTitle(id, "Transmission fraction");
    manager->SetH1Plotting(id, true);
    return id;
}

G4int CreateHalfLine(G4AnalysisManager* manager, const G4String& name,
                     const std::vector<G4double>& edges,
                     const std::vector<G4double>& xValues) {
    const auto id = CreateHistogram(manager, name, "50% transmission reference",
                                    edges, "");
    for (const auto x : xValues) manager->FillH1(id, x, 0.5);
    return id;
}

G4int Apply(G4UImanager* ui, const G4String& command) {
    const auto status = ui->ApplyCommand(command);
    if (status != 0) {
        G4cerr << "Geant4 UI command failed (" << status << "): " << command << G4endl;
    }
    return status;
}

int main(int argc, char** argv) {
    if (argc > 3) {
        std::cerr << "Usage: Project5Plot [scan.csv] [output.pdf]\n";
        return 1;
    }
    const std::string csvPath = argc > 1
        ? argv[1]
        : "results/project5_sweep/transmission_vs_thickness.csv";

    try {
        const auto points = ReadCsv(csvPath);
        std::map<std::string, std::vector<ScanPoint>> byMaterial;
        for (const auto& point : points) byMaterial[point.material].push_back(point);

        const std::vector<std::string> materials = {"G4_Pb", "G4_CONCRETE"};
        for (const auto& material : materials) {
            if (byMaterial[material].size() < 2) {
                throw std::runtime_error("CSV must contain at least two points for " + material);
            }
            std::sort(byMaterial[material].begin(), byMaterial[material].end(),
                      [](const auto& a, const auto& b) { return a.thicknessCm < b.thicknessCm; });
        }

        auto* runManager = G4RunManagerFactory::CreateRunManager(G4RunManagerType::Serial);
        runManager->SetUserInitialization(new PlotWorld());
        runManager->SetUserInitialization(new FTFP_BERT());
        runManager->SetUserInitialization(new PlotActions());

        auto* analysis = G4AnalysisManager::Instance();
        analysis->SetVerboseLevel(0);
        std::map<std::string, MaterialHistograms> histograms;
        for (const auto& material : materials) {
            const auto& rows = byMaterial[material];
            std::vector<G4double> thicknessValues;
            std::vector<G4double> arealValues;
            for (const auto& row : rows) {
                thicknessValues.push_back(row.thicknessCm);
                arealValues.push_back(row.arealDensity);
            }

            const auto thicknessEdges = BinEdges(thicknessValues);
            const auto arealEdges = BinEdges(arealValues);
            const std::string shortName = material == "G4_Pb" ? "Lead" : "Concrete";

            MaterialHistograms ids;
            ids.thickness = CreateHistogram(analysis, material + "_thickness",
                shortName + ": Transmission vs Thickness (cm)", thicknessEdges, "Thickness (cm)");
            ids.arealDensity = CreateHistogram(analysis, material + "_areal",
                shortName + ": Transmission vs Areal Density (g/cm2)", arealEdges, "Areal density (g/cm2)");
            ids.thicknessHalfLine = CreateHalfLine(analysis, material + "_thickness_half",
                thicknessEdges, thicknessValues);
            ids.arealHalfLine = CreateHalfLine(analysis, material + "_areal_half",
                arealEdges, arealValues);

            for (const auto& row : rows) {
                analysis->FillH1(ids.thickness, row.thicknessCm, row.transmission);
                analysis->FillH1(ids.arealDensity, row.arealDensity, row.transmission);
            }
            histograms[material] = ids;
        }

        G4UIExecutive* uiSession = nullptr;
        char* uiArguments[] = {argv[0], nullptr};
        uiSession = new G4UIExecutive(1, uiArguments);
        auto* visManager = new G4VisExecutive();
        visManager->Initialize();

        runManager->Initialize();
        auto* ui = G4UImanager::GetUIpointer();
        const std::vector<G4String> commands = {
            "/vis/sceneHandler/create TSG project5-plot-handler",
            "/vis/viewer/create project5-plot-handler project5-plot-viewer 1200x900-0+0",
            "/vis/viewer/set/background 1 1 1",
            "/vis/viewer/zoomTo 1",
            "/vis/viewer/set/viewpointVector 0 0 1",
            "/vis/plotter/create project5-plots",
            "/vis/scene/create project5-plot-scene",
            "/vis/scene/add/plotter project5-plots",
            "/vis/sceneHandler/attach project5-plot-scene",
            "/vis/plotter/setLayout project5-plots 2 2",
        };
        for (const auto& command : commands) {
            if (Apply(ui, command) != 0) throw std::runtime_error("Could not initialize Geant4 plotter.");
        }

        const auto lead = histograms.at("G4_Pb");
        const auto concrete = histograms.at("G4_CONCRETE");
        const std::vector<G4String> plotCommands = {
            "/vis/plotter/add/h1 " + std::to_string(lead.thickness) + " project5-plots 0",
            "/vis/plotter/add/h1 " + std::to_string(lead.thicknessHalfLine) + " project5-plots 0",
            "/vis/plotter/add/h1 " + std::to_string(concrete.thickness) + " project5-plots 1",
            "/vis/plotter/add/h1 " + std::to_string(concrete.thicknessHalfLine) + " project5-plots 1",
            "/vis/plotter/add/h1 " + std::to_string(lead.arealDensity) + " project5-plots 2",
            "/vis/plotter/add/h1 " + std::to_string(lead.arealHalfLine) + " project5-plots 2",
            "/vis/plotter/add/h1 " + std::to_string(concrete.arealDensity) + " project5-plots 3",
            "/vis/plotter/add/h1 " + std::to_string(concrete.arealHalfLine) + " project5-plots 3",
            "/vis/plotter/addRegionParameter project5-plots 0 bins_style.0.color red",
            "/vis/plotter/addRegionParameter project5-plots 0 bins_style.0.line_width 3",
            "/vis/plotter/addRegionParameter project5-plots 1 bins_style.0.color blue",
            "/vis/plotter/addRegionParameter project5-plots 1 bins_style.0.line_width 3",
            "/vis/plotter/addRegionParameter project5-plots 2 bins_style.0.color red",
            "/vis/plotter/addRegionParameter project5-plots 2 bins_style.0.line_width 3",
            "/vis/plotter/addRegionParameter project5-plots 3 bins_style.0.color blue",
            "/vis/plotter/addRegionParameter project5-plots 3 bins_style.0.line_width 3",
            "/vis/plotter/addRegionParameter project5-plots 0 infos_style.visible false",
            "/vis/plotter/addRegionParameter project5-plots 1 infos_style.visible false",
            "/vis/plotter/addRegionParameter project5-plots 2 infos_style.visible false",
            "/vis/plotter/addRegionParameter project5-plots 3 infos_style.visible false",
            "/vis/plotter/addRegionParameter project5-plots 0 x_axis.title \"Thickness (cm)\"",
            "/vis/plotter/addRegionParameter project5-plots 1 x_axis.title \"Thickness (cm)\"",
            "/vis/plotter/addRegionParameter project5-plots 2 x_axis.title \"Areal density (g/cm2)\"",
            "/vis/plotter/addRegionParameter project5-plots 3 x_axis.title \"Areal density (g/cm2)\"",
            "/vis/plotter/addRegionParameter project5-plots 0 y_axis.title \"Transmission fraction\"",
            "/vis/plotter/addRegionParameter project5-plots 1 y_axis.title \"Transmission fraction\"",
            "/vis/plotter/addRegionParameter project5-plots 2 y_axis.title \"Transmission fraction\"",
            "/vis/plotter/addRegionParameter project5-plots 3 y_axis.title \"Transmission fraction\"",
            "/vis/plotter/addRegionParameter project5-plots 0 bins_style.1.color black",
            "/vis/plotter/addRegionParameter project5-plots 1 bins_style.1.color black",
            "/vis/plotter/addRegionParameter project5-plots 2 bins_style.1.color black",
            "/vis/plotter/addRegionParameter project5-plots 3 bins_style.1.color black",
        };
        for (const auto& command : plotCommands) {
            if (Apply(ui, command) != 0) throw std::runtime_error("Could not attach histograms to the plotter.");
        }

        std::cout << "Loaded " << points.size() << " scan points from " << csvPath << "\n";
        for (const auto& material : materials) {
            const auto t50 = HalfTransmissionThickness(byMaterial[material]);
            if (t50 > 0) std::cout << material << " T=0.5 thickness: " << t50 << " cm\n";
            else std::cout << material << " T=0.5 was not bracketed by this scan.\n";
        }

        runManager->BeamOn(1);
        if (argc > 2) {
            const G4String exportCommand = "/vis/tsg/export gl2ps_pdf " + G4String(argv[2]);
            if (Apply(ui, exportCommand) != 0) {
                throw std::runtime_error("Could not export the Geant4 plot to PDF: " + std::string(argv[2]));
            }
            std::cout << "Exported Geant4 plot PDF to " << argv[2] << "\n";
        }
        uiSession->SessionStart();

        delete uiSession;
        delete visManager;
        delete runManager;
    } catch (const std::exception& error) {
        std::cerr << "Project5Plot: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
