#include "HybridMCStatsRun2.h"

int main(int argc, char* argv[]) {
    return suep::write_hybrid_run2_cards(argc, argv, suep::CountingCRStats::AutoMCStats);
}
