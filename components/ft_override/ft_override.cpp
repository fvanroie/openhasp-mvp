#include "include/freetype/config/ftstdlib.h"  // for Freetype config overrides

#include "Hasp.hpp"
#include "lvgl.h"

extern "C" {

void *hasp_ft_calloc(size_t count, size_t size)
{
    // Roep hier jouw HASP allocator aan
    return NULL;
}

void hasp_ft_free(void *ptr)
{
    // Roep hier jouw HASP free functie aan
}

// Voeg hier ook je andere functies voor FreeType toe
}
