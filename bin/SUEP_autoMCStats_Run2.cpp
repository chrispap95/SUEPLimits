#include "CountingCard.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <array>
#include <vector>
#include <string>
#include <tuple>
#include "CombineHarvester/CombineTools/interface/CombineHarvester.h"
#include "CombineHarvester/CombineTools/interface/Observation.h"
#include "CombineHarvester/CombineTools/interface/Process.h"
#include "CombineHarvester/CombineTools/interface/Utilities.h"
#include "CombineHarvester/CombineTools/interface/Systematics.h"
#include "CombineHarvester/CombineTools/interface/BinByBin.h"

using namespace std;

string get_com_energy(const string& year) {
    if (year.substr(0, 3) == "201") return "13TeV";
    if (year.substr(0, 3) == "202") return "13p6TeV";
    throw runtime_error("Invalid year format: " + year);
}

bool check_histogram_exists(TFile* file, const string& hist_name) {
    if (!file || file->IsZombie()) return false;
    TH1* hist = dynamic_cast<TH1*>(file->Get(hist_name.c_str()));
    return (hist != nullptr);
}

int main(int argc, char* argv[]) try {
    if (argc < 5) {
        cout << "Usage: " << argv[0] 
        << " <input root file>" << " <signal list txt file>" 
        << " <signal region (SR_high_temp or SR_low_temp)>" 
        << " <list of years to include>" << endl;
        return 1;
    }

    vector<string> years;
    for (int i = 4; i < argc; ++i) {
        string year(argv[i]);
        years.push_back(year);
    }
    
    // Load signal region
    string signal_region(argv[3]);
    if (signal_region != "SR_high_temp" && signal_region != "SR_low_temp") {
        cerr << "Error: Invalid signal region" << endl;
        return 1;
    }

    // Load input file
    const string input_stem = suep::input_file_stem(argv[1], years);
    const string filename = std::filesystem::path(input_stem).filename().string();
    string aux = string(getenv("CMSSW_BASE")) + "/src/auxiliaries/";

    // Open the input files and check if they exist
    vector<TFile*> rootfiles(years.size());
    vector<bool> counting_eras(years.size());
    for (size_t i = 0; i < years.size(); ++i) {
        const string filename_i = input_stem + "_" + years[i] + ".root";
        cout << "Opening input file: " << filename_i << endl;
        rootfiles[i] = TFile::Open(filename_i.c_str());
        if (!rootfiles[i] || rootfiles[i]->IsZombie()) {
            cerr << "Error: Unable to open input file: " << filename_i << endl;
            return 1;
        }
        const string era = get_com_energy(years[i]) + "_" + years[i];
        counting_eras[i] = suep::has_counting_regions(*rootfiles[i], era, signal_region);
    }

    // Load signal list
    string signal_list(argv[2]);
    ifstream file(signal_list);
    if (!file.is_open()) {
        cerr << "Error: Unable to open signal list file" << endl;
        return 1;
    }
    vector<string> signals;
    string line;
    while (file >> line) {
        signals.push_back(line);
    }
    file.close();

    for (auto signal : signals) {
        ch::CombineHarvester cb;

        for (size_t i = 0; i < years.size(); ++i) {
            string era = get_com_energy(years[i]) + "_" + years[i];

            // Check if the histogram exists in the input file
            string hist_name = "CR_QCD_" + era + "/" + signal + "_" + era;
            if (!check_histogram_exists(rootfiles[i], hist_name)) {
                cerr << "Warning: Histogram " << hist_name << " does not exist in file: " 
                     << rootfiles[i]->GetName() << "\tSkipping..." << endl;
                continue;
            }
            
            ch::Categories cats = {
                {1, string("CR_QCD") + string("_") + era}, 
                {2, string("CR_DY") + string("_") + era}, 
                {3, signal_region + "_" + era}
            };

            // Observations
            cb.AddObservations({"*"}, {"SUEP"}, {era}, {"muon"}, cats);

            // Bkg processes
            vector<string> bkg_procs = {
                "QCD", "DY", "TT", "ST", "VV+VVV", "WJets", "TTV", "Higgs"
            };
            cb.AddProcesses(
                {"*"}, {"SUEP"}, {era}, {"muon"}, bkg_procs, cats, false
            );

            // Sig process
            cb.AddProcesses(
                {"*"}, {"SUEP"}, {era}, {"muon"}, {signal}, cats, true
            );
        }

        // Add scaling systematics
        cb.cp().backgrounds().AddSyst(
            cb, 
            "lumi_$ERA", 
            "lnN", 
            ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2016"}, 1.01)
                ({"13TeV_2017"}, 1.02)
                ({"13TeV_2018"}, 1.015)
        );
        cb.cp().signals().AddSyst(
            cb, 
            "lumi_$ERA", 
            "lnN", 
            ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2016"}, 1.01)
                ({"13TeV_2017"}, 1.02)
                ({"13TeV_2018"}, 1.015)
        );
        cb.cp().backgrounds().AddSyst(
            cb, 
            "lumi_13TeV_201620172018", 
            "lnN", 
            ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2016"}, 1.006)
                ({"13TeV_2017"}, 1.009)
                ({"13TeV_2018"}, 1.02)
        );
        cb.cp().signals().AddSyst(
            cb, 
            "lumi_13TeV_201620172018", 
            "lnN", 
            ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2016"}, 1.006)
                ({"13TeV_2017"}, 1.009)
                ({"13TeV_2018"}, 1.02)
        );
        cb.cp().backgrounds().AddSyst(
            cb, 
            "lumi_13TeV_20172018", 
            "lnN", 
            ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2017"}, 1.006)
                ({"13TeV_2018"}, 1.002)
        );
        cb.cp().signals().AddSyst(
            cb, 
            "lumi_13TeV_20172018", 
            "lnN", 
            ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2017"}, 1.006)
                ({"13TeV_2018"}, 1.002)
        );

        // Add shape systematics
        // Apply the common correlated systematics to all processes
        vector<string> common_shape_corr_systematics = {
            "PUReweight_13TeV",
            "LHEPdf_13TeV",
            "LHEScaleMuF_13TeV",
            "LHEScaleMuR_13TeV"
        };
        for (auto syst : common_shape_corr_systematics) {
            cb.cp().backgrounds().AddSyst(
                cb, 
                syst, 
                "shape", 
                ch::syst::SystMap<>::init(1.0)
            );
            cb.cp().signals().AddSyst(
                cb, 
                syst, 
                "shape", 
                ch::syst::SystMap<>::init(1.0)
            );
        }

        // Apply the common uncorrelated systematics to all processes
        vector<string> common_shape_uncorr_systematics = {"TrigSF", "L1PreFire", "MuonSF"};
        for (auto syst : common_shape_uncorr_systematics) {
            cb.cp().backgrounds().AddSyst(
                cb, 
                syst + string("_$ERA"), 
                "shape", 
                ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2016"}, 1)
                ({"13TeV_2017"}, 1)
                ({"13TeV_2018"}, 1)
            );
            cb.cp().signals().AddSyst(
                cb, 
                syst + string("_$ERA"), 
                "shape", 
                ch::syst::SystMap<ch::syst::era>::init
                ({"13TeV_2016"}, 1)
                ({"13TeV_2017"}, 1)
                ({"13TeV_2018"}, 1)
            );
        }

        // Track efficiency systematic applies only to SR_low_temp
        if (signal_region == "SR_low_temp") {
            for (size_t i = 0; i < years.size(); ++i) {
                string era = get_com_energy(years[i]) + "_" + years[i];

                // Check if the histogram exists in the input file
                string hist_name = "SR_low_temp_" + era + "/" + signal + "_TrkEff_" + era + "Up_" + era;
                if (!check_histogram_exists(rootfiles[i], hist_name)) {
                    cerr << "Warning: Histogram " << hist_name << " does not exist in file: " 
                        << rootfiles[i]->GetName() << "\tSkipping..." << endl;
                    continue;
                }

                cb.cp().backgrounds().bin({signal_region + "_" + era}).era({era}).AddSyst(
                    cb, 
                    "TrkEff_" + era, 
                    "shape", 
                    ch::syst::SystMap<>::init(1.0)
                );
                cb.cp().signals().bin({signal_region + "_" + era}).era({era}).AddSyst(
                    cb, 
                    "TrkEff_" + era,
                    "shape", 
                    ch::syst::SystMap<>::init(1.0)
                );
            }
        }
        
        // Apply PS systematics to all samples except QCD
        vector<string> PS_shape_systematics = {
            "ISR_13TeV",
            "FSR_13TeV"
        };
        for (auto syst : PS_shape_systematics) {
            cb.cp().backgrounds().process(
                {"DY", "TT", "ST", "VV+VVV", "WJets", "TTV", "Higgs"}
            ).AddSyst(
                cb, 
                syst, 
                "shape", 
                ch::syst::SystMap<>::init(1.0)
            );
            cb.cp().signals().AddSyst(
                cb, 
                syst, 
                "shape", 
                ch::syst::SystMap<>::init(1.0)
            );
        }

        // Add rateParam's 
        cb.cp().backgrounds().process({"QCD"}).AddSyst(
            cb, "k_QCD_13TeV", "rateParam", ch::syst::SystMap<>::init(1.0)
        );
        cb.cp().backgrounds().process({"DY"}).AddSyst(
            cb, "k_DY_13TeV", "rateParam", ch::syst::SystMap<>::init(1.0)
        );
        
        bool needs_shape_file = false;
        for (size_t i = 0; i < years.size(); ++i) {
            string era = get_com_energy(years[i]) + "_" + years[i];

            if (cb.cp().era({era}).bin_set().empty()) continue;
            if (counting_eras[i]) {
                suep::fill_counting_era(cb, *rootfiles[i], era);
                continue;
            }
            needs_shape_file = true;
            cb.cp().era({era}).ExtractShapes(
                rootfiles[i]->GetName(),
                "$BIN/$PROCESS_" + era,
                "$BIN/$PROCESS_$SYSTEMATIC_" + era
            );
 
            // AutoMCStats for CRs
            cb.cp().bin({"CR_QCD_" + era, "CR_DY_" + era}).SetAutoMCStats(cb, 5);
            cb.cp().bin({signal_region + string("_") + era}).SetAutoMCStats(cb, 0);
        }

        const string card = aux + "cards/" + filename + "_" + signal + "_Run2_13TeV";
        suep::write_card(cb, card, needs_shape_file);

        cout << ">> Created datacard for signal point: " << signal << endl;
    }
    
    return 0;
} catch (const std::exception& error) {
    cerr << "Error: " << error.what() << endl;
    return 1;
}
