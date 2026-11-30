#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dango_pet.h"

void personality_init(pet_personality_t *personality, pet_path_t path,
                      uint32_t seed);
bool personality_valid(const pet_personality_t *personality);
void personality_record(pet_personality_t *personality, int8_t energy,
                        int8_t perception, int8_t decision,
                        int8_t lifestyle, uint8_t weight);
void personality_record_care(pet_personality_t *personality,
                             pet_profile_care_t care, bool favorite);
void personality_record_game(pet_personality_t *personality,
                             uint8_t game_index, bool explore);
int16_t personality_score(const pet_personality_t *personality,
                          pet_personality_axis_t axis);
uint8_t personality_confidence(const pet_personality_t *personality);
bool personality_stable(const pet_personality_t *personality);
void personality_code(const pet_personality_t *personality, char code[5]);
