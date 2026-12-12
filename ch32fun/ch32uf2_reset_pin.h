#pragma once

// Define the full part-number macro in application builds. MCU_PACKAGE describes
// memory layout in ch32fun and cannot distinguish packages with a reset pin.
// Unknown X03x packages do not compile in double-tap entry.
#if defined(CH32X03x)
    #if defined(CH32X033F8P6) || defined(CH32X035C8T6) || defined(CH32X035F7P6) || defined(CH32X035G8R6) || defined(CH32X035R8T6)
        #define CH32UF2_HAS_RESET_PIN 1
    #else
        #define CH32UF2_HAS_RESET_PIN 0
    #endif
#else
    #define CH32UF2_HAS_RESET_PIN 1
#endif
