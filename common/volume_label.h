#pragma once

#ifndef CH32UF2_VOLUME_LABEL

    // Keep each FAT volume label padded to exactly 11 bytes.
    #if defined(CH32H417)
        #define CH32UF2_VOLUME_LABEL "32H417 UF2 "
    #elif defined(CH32V10x)
        #define CH32UF2_VOLUME_LABEL "32V103 UF2 "
    #elif defined(CH32V20x_D8W)
        #define CH32UF2_VOLUME_LABEL "32V208 UF2 "
    #elif defined(CH32V20x)
        #define CH32UF2_VOLUME_LABEL "32V20x UF2 "
    #elif defined(CH32V30x)
        #define CH32UF2_VOLUME_LABEL "32V30x UF2 "
    #elif defined(CH32V467)
        #define CH32UF2_VOLUME_LABEL "32V467 UF2 "
    #elif defined(CH32X03x)
        #define CH32UF2_VOLUME_LABEL "32X03x UF2 "
    #elif defined(CH32X315)
        #define CH32UF2_VOLUME_LABEL "32X315 UF2 "
    #elif CH32UF2_CH5XX_LOADER
        #define CH32UF2_VOLUME_LABEL CH32UF2_PACKAGE " UF2 "
    #else
        #define CH32UF2_VOLUME_LABEL "CH32 UF2   "
    #endif

#endif
