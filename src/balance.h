#pragma once
// Balance (v122): the campaign's pacing, tuned against the design's bottom-up model (docs/balance.md, measured with
// tools/pacing.cpp). Headless: content.cpp applies it while it resolves the recipe tables.
//   Bills: a content station's or machine's recipe (one of src/balance_data.h's, stage 4 Mechanical Power on) asks
//          for more of each input the later its stage: a mill is a building, a data centre is a building full of racks.
//   Time:  the processes those stations run take longer the later the stage (the industry works while you do).
// Materials and parts (ingots, wire, tubes, chips) keep their own recipes: only what is built once grows, so the
// cost of a part never compounds down the chain. Stages 0-3 (the first night to bronze) are left as they are.
// Difficulty sets how much of that growth applies: Peaceful none (the light bills), Easy half, Normal all,
// Expert 1.25x, Master 1.5x. Survival's own difficulty rules are in survival.cpp.
#include <cstdint>

struct BalStage { int item; uint8_t stage; };
int balanceStage(int item);           // a station's or machine's tech stage (src/balance_data.h), -1: not scaled
float balanceBillMul(int stage);      // what its recipe's inputs are multiplied by, at the current difficulty
float balanceTimeMul(int stage);      // what its processes' seconds are multiplied by
int balanceScaleIn(int stage, int n, int stackMax);  // an input count, scaled (rounded up, at most 3 stacks)
// The difficulty the content tables are resolved for (surv::Diff). Changing it re-resolves them (contentInit).
void balanceSetDifficulty(int diff);
int balanceDifficulty();
