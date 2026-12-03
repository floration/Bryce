// Prints every roster species: index, name, plan, length and height (for model pictures and checks).
#include "biomes.h"
#include "mob_data.h"
#include <cstdio>
int main() { for (int i = 0; i < SPECIES_N; i++) printf("%d\t%s\t%d\t%.2f\t%.2f\n", i, SPECIES[i].name, SPECIES[i].plan, SPECIES[i].len, SPECIES[i].height); }
