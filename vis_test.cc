
#include "G4RunManagerFactory.hh"
#include "G4UIExecutive.hh"
#include "G4VisExecutive.hh"
#include "G4VUserDetectorConstruction.hh"
#include "G4NistManager.hh"
#include "G4Box.hh"
#include "G4LogicalVolume.hh"
#include "G4PVPlacement.hh"
#include "G4SystemOfUnits.hh"
#include "G4VisAttributes.hh"
#include "G4Colour.hh"
#include "FTFP_BERT.hh"

class TestDetector : public G4VUserDetectorConstruction {
public:
    G4VPhysicalVolume* Construct() override {
        auto nist = G4NistManager::Instance();
        auto material = nist->FindOrBuildMaterial("G4_Galactic");

        auto solid = new G4Box("World", 10*cm, 10*cm, 10*cm);
        auto logical = new G4LogicalVolume(solid, material, "WorldLogical");

        auto physical = new G4PVPlacement(
            nullptr, G4ThreeVector(), logical, "World",
            nullptr, false, 0
        );

        logical->SetVisAttributes(
            new G4VisAttributes(G4Colour(0.2, 0.7, 0.9))
        );

        return physical;
    }
};

int main(int argc, char** argv) {
    auto ui = new G4UIExecutive(argc, argv);

    auto runManager =
        G4RunManagerFactory::CreateRunManager(G4RunManagerType::Serial);

    runManager->SetUserInitialization(new TestDetector());
    runManager->SetUserInitialization(new FTFP_BERT());

    auto visManager = new G4VisExecutive();
    visManager->Initialize();

    ui->SessionStart();

    delete visManager;
    delete runManager;
    delete ui;

    return 0;
}
