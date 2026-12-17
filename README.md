# Limits for the Muon Counting SUEP analysis

## Initial setup

To setup the area, do the following:
```bash
wget https://raw.githubusercontent.com/chrispap95/SUEPLimits/refs/heads/main/setup.sh
./setup.sh
cd CMSSW_14_1_0_pre4/src
cmsenv
```

The `run_*.sh` scripts contain examples for scan production and fits.

## Single-bin control regions

This example builds the card makers and produces a 2018 high-temperature card from `$CMSSW_BASE/src` in a CMSSW shell.

```bash
scram b -j 4
model=GluGluToSUEP_mS125.000_mPhi8.000_T8.000_modeleptonic
SUEP_hybridMCStats_Run2 auxiliaries/input/SUEP_mergedCRs_signal_scale0.0001_2018.root \
    <(printf '%s\n' "$model") SR_high_temp 2018
card="auxiliaries/cards/SUEP_mergedCRs_signal_scale0.0001_${model}_Run2_13TeV.txt"
PYTHONNOUSERSITE=1 text2workspace.py "$card" -m 125 \
    -o "auxiliaries/workspaces/${model}_2018.root"
```

For a scan, pass a text file containing one signal name per line. Use separate model lists for `SR_low_temp` and `SR_high_temp` because the output filename is keyed by signal. For multiple years, pass the common input filename without the year suffix, followed by the model list, signal region, and years.

The Run 2 and Run 3 card makers detect counting inputs when `CR_QCD`, `CR_DY`, and the selected signal region each have one visible data bin. Observations and process rates come from bin 1. Each configured template uncertainty uses the two `lnN` factors `Down / nominal` and `Up / nominal`, in that order. CombineHarvester marks counting channels with `shapes ... FAKE`. A card containing only counting channels is self-contained.

For a positive process yield `y` and bin error `s`, the effective MC count is `(y/s)²`. Below 10 effective events, the card uses `gmN` with the nearest integer count `N` and coefficient `y/N`. When the rounded count is zero or the effective count is at least 10, the card uses `lnN` with factor `1 + s/y`. A zero bin error contributes no MC statistical nuisance. A template variation to or from zero cannot be represented by a multiplicative `lnN` and is reported as an error.

To use Combine's automatic MC statistics in the control regions, run `SUEP_autoMCStatsCR_Run2` or `SUEP_autoMCStatsCR_Run3` with the same arguments as `SUEP_hybridMCStats_Run2` or `SUEP_hybridMCStats_Run3`. It writes `autoMCStats 5 0 1` for each year's QCD and DY control regions, including single-bin inputs. The signal region uses the hybrid builder's explicit MC statistical nuisances. The new card and its companion file are written under `auxiliaries/cards/` with the suffixes `_autoMCStatsCR.txt` and `_autoMCStatsCR.root`. Keep them together so Combine can read the nominal CR bin errors.
