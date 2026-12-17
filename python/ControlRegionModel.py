"""Fit the two control-region background totals in SUEP counting cards."""

import math
import re

import ROOT
from HiggsAnalysis.CombinedLimit.PhysicsModel import PhysicsModel


class ControlRegionModel(PhysicsModel):
    def doParametersOfInterest(self):
        super().doParametersOfInterest()
        self.groups = {}
        self.scaled = {}
        for energy in ("13TeV", "13p6TeV"):
            bins = [b for b in self.DC.bins if f"_{energy}_" in b]
            if not bins:
                continue
            # CombineHarvester marks counting bins with FAKE. Keep the original
            # shared rates if any era in this run uses real shape templates.
            if any(mapping != ["FAKE"] for b in bins for mapping in
                   self.DC.shapeMap.get(b, self.DC.shapeMap.get("*", {})).values()):
                continue
            rates = {}
            for b in bins:
                for p in ("QCD", "DY"):
                    if not self.DC.exp[b].get(p, 0):
                        continue
                    key = f"{b}AND{p}"
                    entries = self.DC.rateParams.get(key, [])
                    matches = [entry for entry in entries
                               if entry[0][0] in (f"k_{p}_{energy}", f"rate_{p}_{energy}")]
                    if len(matches) != 1:
                        raise ValueError(f"Expected one shared {p} normalization for {b}")
                    spec, bounds = matches[0]
                    name = spec[0]
                    if spec[-1] != 0 or bounds or float(spec[1]) != 1:
                        raise ValueError(f"Expected a freely floating unit rateParam for {name}")
                    if rates.setdefault(p, name) != name:
                        raise ValueError(f"Inconsistent {p} rateParams across {energy} eras")
                    self.DC.rateParams[key] = [entry for entry in entries if entry != matches[0]]
                    self.scaled[b, p] = name
            if set(rates) != {"QCD", "DY"}:
                raise ValueError(f"Missing QCD or DY normalization for {energy}")
            self.groups[energy] = bins, rates
        if self.groups:
            # Ensure Combine builds a ProcessNormalization even for a process
            # whose only original modifier was its free rateParam.
            self.modelBuilder.factory_("suepUnitScale[1]")

    def getYieldScale(self, bin, process):
        if (bin, process) in self.scaled:
            return "suepUnitScale"
        return super().getYieldScale(bin, process)

    def done(self):
        if not self.groups:
            return
        w = self.modelBuilder.out
        shifts = []
        for energy, (bins, rates) in self.groups.items():
            # M[i,j] is the yield of background j in control region i for a
            # unit scale. Sum eras here since the original k's are shared.
            matrix = []
            residuals = []
            for region in ("QCD", "DY"):
                cr_bins = [b for b in bins if re.search(rf"(?:^|_)CR_{region}_{energy}_", b)]
                if not cr_bins:
                    raise ValueError(f"Missing CR_{region} for {energy}")
                terms = {"QCD": [], "DY": [], "other": []}
                for b in cr_bins:
                    for p, nominal in self.DC.exp[b].items():
                        if not nominal or self.DC.isSignal[p]:
                            continue
                        norm = w.arg(f"n_exp_bin{b}_proc_{p}")
                        if (b, p) in self.scaled:
                            # The original norm will receive the derived scale
                            # below. Clone its unscaled form to avoid a cycle.
                            unit_name = f"suepUnit_{b}_{p}"
                            w.safe_import(norm.clone(unit_name), ROOT.RooFit.RecycleConflictNodes())
                            terms[p].append(w.arg(unit_name))
                        else:
                            terms["other"].append(norm)

                tag = f"{region}_{energy}"
                qcd, dy, other = [self.sum_terms(f"suepCR_{tag}_{p}", terms[p])
                                  for p in ("QCD", "DY", "other")]
                matrix.append((qcd, dy))
                nominal = qcd.getVal() + dy.getVal() + other.getVal()
                observed = sum(self.DC.obs[b] for b in cr_bins)
                step = math.sqrt(max(observed, 1.0))
                # Zero is a convenient observed-fit start. The stored default
                # reproduces the original nominal background for blind Asimov fits.
                shift = self.modelBuilder.factory_(f"crShift_{tag}[{(nominal - observed) / step:.17g}]")
                shift.setConstant(False)
                shift.setError(1.)
                shift.setAttribute("flatParam")
                self.modelBuilder.extraNuisances.append(shift)
                shifts.append(shift)
                residuals.append(self.formula(f"suepResidual_{tag}",
                                              f"{observed:.17g}+{step:.17g}*@0-@1", shift, other))

            (a, b), (c, d) = matrix
            det = self.formula(f"suepDet_{energy}", "@0*@3-@1*@2", a, b, c, d)
            if abs(det.getVal()) <= 1.e-12 * max(abs(a.getVal()*d.getVal()), abs(b.getVal()*c.getVal())):
                raise ValueError(f"CR_QCD and CR_DY do not independently determine the two rates for {energy}")
            x, y = residuals
            self.formula(rates["QCD"], "(@0*@1-@2*@3)/@4", x, d, b, y, det)
            self.formula(rates["DY"], "(@0*@1-@2*@3)/@4", a, y, c, x, det)

        for (b, p), scale in self.scaled.items():
            w.function(f"n_exp_bin{b}_proc_{p}").addOtherFactor(w.function(scale))

        # Start an observed fit at the CR data and the modes of the auxiliary
        # Poisson constraints. Preserve Combine's defaults for toy generation.
        starts = [(v, 0.) for v in shifts] + [(w.var("r"), 0.)]
        starts += [(w.var(n), args[0]) for n, _, kind, args, _ in self.DC.systs if kind == "gmN"]
        args = ROOT.RooArgSet()
        defaults = [v.getVal() for v, _ in starts]
        for v, value in starts:
            args.add(v)
            v.setVal(value)
        w.saveSnapshot("observedCRStart", args)
        for (v, _), value in zip(starts, defaults):
            v.setVal(value)

    def sum_terms(self, name, terms):
        if not terms:
            return self.modelBuilder.factory_(f"{name}[0]")
        if len(terms) == 1:
            return terms[0]
        return self.formula(name, "+".join(f"@{i}" for i in range(len(terms))), *terms)

    def formula(self, name, expression, *terms):
        w = self.modelBuilder.out
        args = ROOT.RooArgList()
        for term in terms:
            args.add(term)
        w.safe_import(ROOT.RooFormulaVar(name, name, expression, args), ROOT.RooFit.RecycleConflictNodes())
        return w.function(name)


controlRegionModel = ControlRegionModel()
