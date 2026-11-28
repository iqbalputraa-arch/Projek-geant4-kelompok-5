
#include "G4RunManagerFactory.hh"
#include "G4VUserDetectorConstruction.hh"
#include "G4VUserActionInitialization.hh"
#include "G4VUserPrimaryGeneratorAction.hh"
#include "G4UserRunAction.hh"
#include "G4UserSteppingAction.hh"

#include "G4NistManager.hh"
#include "G4Material.hh"
#include "G4Box.hh"
#include "G4LogicalVolume.hh"
#include "G4PVPlacement.hh"
#include "G4ParticleGun.hh"
#include "G4ParticleTable.hh"
#include "G4Gamma.hh"
#include "G4SystemOfUnits.hh"
#include "G4PhysicalConstants.hh"
#include "G4Step.hh"
#include "G4Run.hh"
#include "G4ThreeVector.hh"
#include "G4VPhysicalVolume.hh"
#include "G4VisAttributes.hh"
#include "G4Colour.hh"
#include "G4UIExecutive.hh"
#include "G4UImanager.hh"
#include "G4VisExecutive.hh"
#include "FTFP_BERT.hh"

#include <iostream>
#include <fstream>
#include <filesystem>
#include <string>
#include <cmath>
#include <vector>

const G4double GAMMA_ENERGY = 1.25 * MeV;

// ======================================
// 1. DETECTOR CONSTRUCTION
// ======================================

class DetectorConstruction
    : public G4VUserDetectorConstruction {

public:

    DetectorConstruction(
        G4String materialName,
        G4double thickness
    )
        : fMaterialName(materialName),
          fThickness(thickness) {}

    G4double GetPlaneZ() const {
        return fThickness / 2 + 5 * cm;
    }

    G4VPhysicalVolume* Construct() override {

        auto nist = G4NistManager::Instance();

        auto worldMaterial =
            nist->FindOrBuildMaterial("G4_Galactic");

        auto shieldMaterial =
            nist->FindOrBuildMaterial(fMaterialName);

        if (!shieldMaterial) {
            G4Exception(
                "DetectorConstruction",
                "MaterialError",
                FatalException,
                "Material not found."
            );
        }

        // World geometry
        auto worldSolid = new G4Box(
            "World",
            30 * cm,
            30 * cm,
            fThickness / 2 + 15 * cm
        );

        auto worldLogical = new G4LogicalVolume(
            worldSolid,
            worldMaterial,
            "WorldLogical"
        );

        auto worldPhysical = new G4PVPlacement(
            nullptr,
            G4ThreeVector(),
            worldLogical,
            "World",
            nullptr,
            false,
            0
        );

        // Shield geometry
        auto shieldSolid = new G4Box(
            "Shield",
            25 * cm,
            25 * cm,
            fThickness / 2
        );

        auto shieldLogical = new G4LogicalVolume(
            shieldSolid,
            shieldMaterial,
            "ShieldLogical"
        );

        new G4PVPlacement(
            nullptr,
            G4ThreeVector(0, 0, 0),
            shieldLogical,
            "Shield",
            worldLogical,
            false,
            0
        );

        const G4Colour shieldColour = fMaterialName == "G4_Pb"
            ? G4Colour(0.55, 0.58, 0.62)
            : G4Colour(0.72, 0.58, 0.38);
        shieldLogical->SetVisAttributes(
            new G4VisAttributes(shieldColour)
        );

        return worldPhysical;
    }

private:

    G4String fMaterialName;
    G4double fThickness;
};

// ======================================
// 2. PRIMARY GENERATOR
// ======================================

class PrimaryGenerator
    : public G4VUserPrimaryGeneratorAction {

public:

    PrimaryGenerator(G4double thickness) {

        gun = new G4ParticleGun(1);

        gun->SetParticleDefinition(
            G4Gamma::Gamma()
        );

        gun->SetParticleEnergy(GAMMA_ENERGY);

        gun->SetParticleMomentumDirection(
            G4ThreeVector(0, 0, 1)
        );

        gun->SetParticlePosition(
            G4ThreeVector(
                0,
                0,
                -thickness / 2 - 5 * cm
            )
        );
    }

    ~PrimaryGenerator() override {
        delete gun;
    }

    void GeneratePrimaries(
        G4Event* event
    ) override {

        gun->GeneratePrimaryVertex(event);
    }

private:

    G4ParticleGun* gun;
};

// ======================================
// 3. RUN ACTION
// ======================================

class RunAction : public G4UserRunAction {

public:

    RunAction(
        G4String material,
        G4double thickness,
        G4double density,
        G4long totalEvents
    )
        : fMaterial(material),
          fThickness(thickness),
          fDensity(density),
          fTotalEvents(totalEvents) {}

    void BeginOfRunAction(
        const G4Run*
    ) override {

        transmitted = 0;
    }

    void CountTransmission() {
        transmitted++;
    }

    void EndOfRunAction(
        const G4Run*
    ) override {

        G4double transmission =
            static_cast<G4double>(transmitted)
            / fTotalEvents;

        G4double arealDensity =
            (fDensity / (g/cm3)) * (fThickness / cm);

        std::cout << "\n========== RESULTS ==========\n";

        std::cout << "Material: "
                  << fMaterial << "\n";

        std::cout << "Thickness: "
                  << fThickness / cm << " cm\n";

        std::cout << "Density: "
                  << fDensity / (g/cm3) << " g/cm3\n";

        std::cout << "Areal density: "
                  << arealDensity << " g/cm2\n";

        std::cout << "Initial gamma: "
                  << fTotalEvents << "\n";

        std::cout << "Transmitted gamma: "
                  << transmitted << "\n";

        std::cout << "Transmission: "
                  << transmission << "\n";

        std::cout << "=============================\n";

        std::ifstream check("results.csv");

        bool exists = check.good();
        check.close();

        std::ofstream output(
            "results.csv",
            std::ios::app
        );

        if (!exists) {
            output
                << "Material,Thickness_cm,Density_g_cm3,"
                << "ArealDensity_g_cm2,N0,Ntrans,Transmission\n";
        }

        output
            << fMaterial << ","
            << fThickness / cm << ","
            << fDensity / (g/cm3) << ","
            << arealDensity << ","
            << fTotalEvents << ","
            << transmitted << ","
            << transmission << "\n";

        output.close();
    }

private:

    G4String fMaterial;

    G4double fThickness;
    G4double fDensity;

    G4long fTotalEvents;

    G4long transmitted = 0;
};

// ======================================
// 4. STEPPING ACTION
// ======================================

class SteppingAction
    : public G4UserSteppingAction {

public:

    SteppingAction(
        RunAction* run,
        G4double planeZ
    )
        : fRunAction(run),
          fPlaneZ(planeZ) {}

    void UserSteppingAction(
        const G4Step* step
    ) override {

        auto track = step->GetTrack();

        // Only primary gamma
        if (track->GetTrackID() != 1)
            return;

        if (track->GetDefinition()
            != G4Gamma::Gamma())
            return;

        auto pre =
            step->GetPreStepPoint()->GetPosition();

        auto post =
            step->GetPostStepPoint()->GetPosition();

        // Detect crossing of scoring plane
        if (pre.z() < fPlaneZ &&
            post.z() >= fPlaneZ) {

            auto direction =
                track->GetMomentumDirection();

            auto energy =
                track->GetKineticEnergy();

            // Count approximately uncollided,
            // forward-going primary photons.
            if (direction.z() > 0.999999 &&
                std::abs(
                    energy - GAMMA_ENERGY
                ) < 1.0 * eV) {

                fRunAction->CountTransmission();
            }

            track->SetTrackStatus(fStopAndKill);
        }
    }

private:

    RunAction* fRunAction;

    G4double fPlaneZ;
};

// ======================================
// 5. ACTION INITIALIZATION
// ======================================

class ActionInitialization
    : public G4VUserActionInitialization {

public:

    ActionInitialization(
        G4String material,
        G4double thickness,
        G4double density,
        G4long events
    )
        : fMaterial(material),
          fThickness(thickness),
          fDensity(density),
          fEvents(events) {}

    void Build() const override {

        auto runAction = new RunAction(
            fMaterial,
            fThickness,
            fDensity,
            fEvents
        );

        SetUserAction(runAction);

        SetUserAction(
            new PrimaryGenerator(fThickness)
        );

        SetUserAction(
            new SteppingAction(
                runAction,
                fThickness / 2 + 5 * cm
            )
        );
    }

private:

    G4String fMaterial;

    G4double fThickness;
    G4double fDensity;

    G4long fEvents;
};

// ======================================
// 6. MAIN PROGRAM
// ======================================

int main(int argc, char** argv) {

    const bool visualize = argc > 1 && std::string(argv[1]) == "--vis";
    const bool exportImage = argc > 1 && std::string(argv[1]) == "--image";
    const int firstArgument = visualize ? 2 : (exportImage ? 3 : 1);
    if (argc != firstArgument + 3) {
        std::cout
            << "Usage:\n"
            << "  ./Project5 material thickness_cm events\n"
            << "  ./Project5 --vis material thickness_cm events\n"
            << "  ./Project5 --image output.png material thickness_cm events\n";
        return 1;
    }

    G4String material = argv[firstArgument];

    G4double thickness =
        std::stod(argv[firstArgument + 1]) * cm;

    G4long events =
        std::stol(argv[firstArgument + 2]);

    if ((material != "G4_Pb" &&
         material != "G4_CONCRETE") ||
        thickness <= 0 ||
        events <= 0) {

        std::cerr << "Invalid parameters.\n";
        return 1;
    }

    auto nist = G4NistManager::Instance();

    auto mat =
        nist->FindOrBuildMaterial(material);

    if (!mat) {
        std::cerr << "Material unavailable.\n";
        return 1;
    }

    G4double density = mat->GetDensity();

    auto runManager = G4RunManagerFactory::CreateRunManager(
        G4RunManagerType::Serial
    );

    runManager->SetUserInitialization(
        new DetectorConstruction(
            material,
            thickness
        )
    );

    runManager->SetUserInitialization(
        new FTFP_BERT()
    );

    runManager->SetUserInitialization(
        new ActionInitialization(
            material,
            thickness,
            density,
            events
        )
    );

    runManager->Initialize();

    G4VisExecutive* visManager = nullptr;
    G4UIExecutive* ui = nullptr;
    if (visualize || exportImage) {
        visManager = new G4VisExecutive();
        visManager->Initialize();
        auto uiManager = G4UImanager::GetUIpointer();

        if (exportImage) {
            const std::filesystem::path imagePath(argv[2]);
            if (imagePath.has_parent_path()) {
                std::filesystem::create_directories(imagePath.parent_path());
            }

            const std::vector<G4String> commands = {
                "/vis/open TSG_OFFSCREEN 1600x1200",
                "/vis/tsg/offscreen/set/file " + imagePath.string(),
                "/vis/drawVolume",
                "/vis/geometry/set/visibility WorldLogical 0",
                "/vis/viewer/set/background 1 1 1",
                "/vis/viewer/set/style wireframe",
                "/vis/viewer/set/viewpointThetaPhi 70 20",
                "/vis/viewer/zoom 1.5",
                "/vis/scene/add/trajectories smooth",
                "/vis/scene/endOfEventAction accumulate 100"
            };
            for (const auto& command : commands) {
                const auto status = uiManager->ApplyCommand(command);
                if (status != 0) {
                    std::cerr << "Geant4 visualization command failed (" << status
                              << "): " << command << "\n";
                    return 1;
                }
            }

            runManager->BeamOn(events);
            const auto status = uiManager->ApplyCommand("/vis/viewer/rebuild");
            if (status != 0) {
                std::cerr << "Could not export Geant4 image to "
                          << imagePath.string() << "\n";
                return 1;
            }
            std::cout << "Geant4 image exported to " << imagePath.string() << "\n";
        } else {
            char* uiArguments[] = {argv[0], nullptr};
            ui = new G4UIExecutive(1, uiArguments);
            uiManager->ApplyCommand("/vis/open OGL");
            uiManager->ApplyCommand("/vis/drawVolume");
            uiManager->ApplyCommand("/vis/viewer/set/viewpointVector 1 1 1");
            uiManager->ApplyCommand("/vis/scene/add/trajectories smooth");
            uiManager->ApplyCommand("/vis/scene/endOfEventAction accumulate");
            uiManager->ApplyCommand("/run/beamOn " + std::to_string(events));
            ui->SessionStart();
        }
    } else {
        runManager->BeamOn(events);
    }

    delete ui;
    delete visManager;
    delete runManager;

    return 0;
}
