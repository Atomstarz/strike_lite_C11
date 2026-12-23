#include "Engine/audio.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    int16_t first[16000];
    int16_t second[16000];
    size_t count;
    size_t i;
    bool any_nonzero = false;

    count = strike_audio_synthesize(STRIKE_SOUND_RIFLE_SHOT, first,
                                    sizeof(first) / sizeof(first[0]), 44100u, 12345u);
    assert(count > 0u);
    assert(strike_audio_synthesize(STRIKE_SOUND_RIFLE_SHOT, second,
                                   sizeof(second) / sizeof(second[0]), 44100u, 12345u) == count);
    assert(memcmp(first, second, count * sizeof(first[0])) == 0);
    for (i = 0u; i < count; ++i) if (first[i] != 0) any_nonzero = true;
    assert(any_nonzero);
    assert(strike_audio_synthesize(STRIKE_SOUND_CLICK, first, 16u, 44100u, 1u) == 0u);
    assert(strike_audio_synthesize((strike_sound_id)STRIKE_SOUND_COUNT, first,
                                   sizeof(first) / sizeof(first[0]), 44100u, 1u) == 0u);
    assert(strcmp(strike_audio_sound_name(STRIKE_SOUND_HEADSHOT), "headshot") == 0);
    assert(strike_audio_get_spec(STRIKE_SOUND_HURT) != NULL);
    puts("audio_test: ok");
    return 0;
}
