#ifndef SUEPLIMITS_SUEPLIMITS_BIN_COUNTINGCARD_H_
#define SUEPLIMITS_SUEPLIMITS_BIN_COUNTINGCARD_H_

#include <cmath>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "TH1.h"
#include "TFile.h"
#include "CombineHarvester/CombineTools/interface/CombineHarvester.h"

namespace suep {

enum class CountingCRStats { Manual, AutoMCStats };

// Accept either the common filename stem with .root or the single year's export.
inline std::string input_file_stem(const std::string& path, const std::vector<std::string>& years) {
  if (std::filesystem::path(path).extension() != ".root") {
    throw std::runtime_error("Expected a .root input filename: " + path);
  }
  std::string stem = path.substr(0, path.size() - 5);
  if (years.size() == 1) {
    const std::string suffix = "_" + years.front();
    if (stem.size() >= suffix.size() && stem.compare(stem.size() - suffix.size(), suffix.size(), suffix) == 0) {
      stem.resize(stem.size() - suffix.size());
    }
  }
  return stem;
}

inline TH1& input_histogram(TFile& file, const std::string& path) {
  auto* hist = file.Get<TH1>(path.c_str());
  if (!hist || hist->GetDimension() != 1) {
    throw std::runtime_error("Expected a TH1 at " + path + " in " + file.GetName());
  }
  return *hist;
}

inline bool has_counting_regions(TFile& file, const std::string& era, const std::string& sr) {
  const std::string observation = "_" + era + "/data_obs_" + era;
  return input_histogram(file, "CR_QCD" + observation).GetNbinsX() == 1 &&
         input_histogram(file, "CR_DY" + observation).GetNbinsX() == 1 &&
         input_histogram(file, sr + observation).GetNbinsX() == 1;
}

inline TH1& counting_histogram(TFile& file, const std::string& path) {
  TH1& hist = input_histogram(file, path);
  if (hist.GetNbinsX() != 1) {
    throw std::runtime_error("Expected one visible bin at " + path + " in " + file.GetName());
  }
  const double yield = hist.GetBinContent(1);
  if (!std::isfinite(yield) || yield < 0.) {
    throw std::runtime_error("Invalid counting yield at " + path + " in " + file.GetName());
  }
  return hist;
}

inline void add_counting_mc_stat(ch::CombineHarvester& cb, const ch::Process& proc,
                                 const TH1& nominal) {
  const double yield = nominal.GetBinContent(1);
  const double error = nominal.GetBinError(1);
  if (error == 0.) return;

  // Keep the bin labels used for the existing manual MC statistical nuisances.
  const std::string region = proc.bin().substr(0, proc.bin().size() - proc.era().size() - 1);
  static const std::map<std::string, std::string> stat_bins = {
      {"CR_QCD", "CRQCDBin0"}, {"CR_DY", "CRDYBin0"},
      {"SR_high_temp", "SRHighTBin0"}, {"SR_low_temp", "SRLowTBin0"}};
  const std::string name = "MCStat" + (proc.signal() ? "SUEP" : proc.process()) +
                           stat_bins.at(region) + "_" + proc.era();
  const double effective_events = std::pow(yield / error, 2);
  if (effective_events >= 0.5 && effective_events < 10.) {
    const int count = static_cast<int>(std::lround(effective_events));
    cb.AddSystFromProc(proc, name, "gmN", false, count, yield / count, 0., "", "");
  } else {
    // A rounded count of zero cannot reproduce a positive nominal rate.
    cb.AddSystFromProc(proc, name, "lnN", false, 0, 1. + error / yield, 0., "", "");
  }
}

inline void fill_counting_era(ch::CombineHarvester& cb, TFile& file, const std::string& era) {
  auto selected = cb.cp().era({era});
  const auto auto_stat_bins = cb.GetAutoMCStatsBins();
  selected.ForEachObs([&](ch::Observation* obs) {
    const auto& data = counting_histogram(file, obs->bin() + "/data_obs_" + era);
    if (auto_stat_bins.count(obs->bin())) {
      obs->set_shape(data, true);
    } else {
      obs->set_rate(data.GetBinContent(1));
    }
  });
  selected.ForEachProc([&](ch::Process* proc) {
    const auto& nominal = counting_histogram(file, proc->bin() + "/" + proc->process() + "_" + era);
    const double error = nominal.GetBinError(1);
    if (!std::isfinite(error) || (nominal.GetBinContent(1) == 0. && error != 0.)) {
      throw std::runtime_error("Cannot model bin error for " + proc->bin() + "/" + nominal.GetName());
    }
    // Combine reads autoMCStats errors from the nominal process histograms.
    if (auto_stat_bins.count(proc->bin())) {
      proc->set_shape(nominal, true);
      return;
    }
    proc->set_rate(nominal.GetBinContent(1));
    add_counting_mc_stat(cb, *proc, nominal);
  });

  // Use the templates already selected by the analysis, before nuisance renaming.
  cb.FilterSysts([&](ch::Systematic* syst) {
    if (syst->era() != era || syst->type() != "shape") return false;
    const std::string prefix = syst->bin() + "/" + syst->process() + "_";
    const std::string variation = prefix + syst->name();
    const double nominal = counting_histogram(file, prefix + era).GetBinContent(1);
    const double down = counting_histogram(file, variation + "Down_" + era).GetBinContent(1);
    const double up = counting_histogram(file, variation + "Up_" + era).GetBinContent(1);
    if (down == nominal && up == nominal) return true;
    if (nominal == 0. || down == 0. || up == 0.) {
      throw std::runtime_error("Cannot represent a variation to or from zero as lnN at " +
                               variation + " in " + file.GetName());
    }
    syst->set_type("lnN");
    syst->set_asymm(true);
    syst->set_value_d(down / nominal);
    syst->set_value_u(up / nominal);
    return false;
  });
}

inline void write_card(ch::CombineHarvester& cb, const std::string& stem, bool needs_shapes) {
  if (cb.bin_set().empty()) throw std::runtime_error("No input categories for " + stem);
  if (needs_shapes) {
    cb.WriteDatacard(stem + ".txt", stem + ".root");
  } else {
    cb.WriteDatacard(stem + ".txt");
  }
}

}  // namespace suep

#endif
