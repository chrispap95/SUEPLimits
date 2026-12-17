#include "HybridMCStatsRun3.h"

int main(int argc, char* argv[]) {
    return suep::write_hybrid_run3_cards(argc, argv, suep::CountingCRStats::AutoMCStats);
}
