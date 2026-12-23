
#include "agnus.h"

namespace LIBAMI {

template<uint8_t nr> auto Agnus::setAudPtH(uint16_t value) -> void {
    AudioDmaChannel& cha = audioDmaChannels[nr];
    cha.ptrLatch &= 0xffff;
    cha.ptrLatch |= value << 16;
    cha.ptrLatch &= dmaChipMemMask;
}

template<uint8_t nr> auto Agnus::setAudPtL(uint16_t value) -> void {
    AudioDmaChannel& cha = audioDmaChannels[nr];
    cha.ptrLatch &= ~0xffff;
    cha.ptrLatch |= value & 0xfffe;
}

auto Agnus::setBpl1ptH(uint16_t value) -> void {
    bpl1pt &= 0xffff;
    bpl1pt |= value << 16;
    bpl1pt &= dmaChipMemMask;
}

auto Agnus::setBpl1ptL(uint16_t value) -> void {
    bpl1pt &= ~0xffff;
    bpl1pt |= value & 0xfffe;
}

auto Agnus::setBpl2ptH(uint16_t value) -> void {
    bpl2pt &= 0xffff;
    bpl2pt |= value << 16;
    bpl2pt &= dmaChipMemMask;
}

auto Agnus::setBpl2ptL(uint16_t value) -> void {
    bpl2pt &= ~0xffff;
    bpl2pt |= value & 0xfffe;
}

auto Agnus::setBpl3ptH(uint16_t value) -> void {
    bpl3pt &= 0xffff;
    bpl3pt |= value << 16;
    bpl3pt &= dmaChipMemMask;
}

auto Agnus::setBpl3ptL(uint16_t value) -> void {
    bpl3pt &= ~0xffff;
    bpl3pt |= value & 0xfffe;
}

auto Agnus::setBpl4ptH(uint16_t value) -> void {
    bpl4pt &= 0xffff;
    bpl4pt |= value << 16;
    bpl4pt &= dmaChipMemMask;
}

auto Agnus::setBpl4ptL(uint16_t value) -> void {
    bpl4pt &= ~0xffff;
    bpl4pt |= value & 0xfffe;
}

auto Agnus::setBpl5ptH(uint16_t value) -> void {
    bpl5pt &= 0xffff;
    bpl5pt |= value << 16;
    bpl5pt &= dmaChipMemMask;
}

auto Agnus::setBpl5ptL(uint16_t value) -> void {
    bpl5pt &= ~0xffff;
    bpl5pt |= value & 0xfffe;
}

auto Agnus::setBpl6ptH(uint16_t value) -> void {
    bpl6pt &= 0xffff;
    bpl6pt |= value << 16;
    bpl6pt &= dmaChipMemMask;
}

auto Agnus::setBpl6ptL(uint16_t value) -> void {
    bpl6pt &= ~0xffff;
    bpl6pt |= value & 0xfffe;
}

template<uint8_t num> auto Agnus::setSprptH(uint16_t value) -> void {
    sprites[num].ptr &= 0xffff;
    sprites[num].ptr |= value << 16;
    sprites[num].ptr &= dmaChipMemMask;
}

template<uint8_t num> auto Agnus::setSprptL(uint16_t value) -> void {
    sprites[num].ptr &= ~0xffff;
    sprites[num].ptr |= value & 0xfffe;
}

auto Agnus::setDskPtH(uint16_t value) -> void {
    dskpt &= 0xffff;
    dskpt |= value << 16;
    dskpt &= dmaChipMemMask;
}

auto Agnus::setDskPtL(uint16_t value) -> void {
    dskpt &= ~0xffff;
    dskpt |= value & 0xfffe;
}

template<uint8_t pos, bool addMod> auto Agnus::fetchPlane() -> void {
    if constexpr ( pos == 1) {
        addrBus = bpl1pt & dmaChipMemMask;
        dataBus = _swapWord(*(uint16_t*) (chipMem + addrBus));
        denise.setBpl1Dat( dataBus );
        bpl1pt += 2;
        if constexpr (addMod) bpl1pt += bpl1Mod;
        busUsage = BUS_USAGE_BPL_1;
    } else if constexpr ( pos == 2) {
        addrBus = bpl2pt & dmaChipMemMask;
        dataBus = _swapWord(*(uint16_t*) (chipMem + addrBus));
        denise.setBpl2Dat( dataBus );
        bpl2pt += 2;
        if constexpr (addMod) bpl2pt += bpl2Mod;
        busUsage = BUS_USAGE_BPL_2;
    } else if constexpr ( pos == 3) {
        addrBus = bpl3pt & dmaChipMemMask;
        dataBus = _swapWord(*(uint16_t*) (chipMem + addrBus));
        denise.setBpl3Dat( dataBus );
        bpl3pt += 2;
        if constexpr (addMod) bpl3pt += bpl1Mod;
        busUsage = BUS_USAGE_BPL_3;
    } else if constexpr ( pos == 4) {
        addrBus = bpl4pt & dmaChipMemMask;
        dataBus = _swapWord(*(uint16_t*) (chipMem + addrBus));
        denise.setBpl4Dat( dataBus );
        bpl4pt += 2;
        if constexpr (addMod) bpl4pt += bpl2Mod;
        busUsage = BUS_USAGE_BPL_4;
    } else if constexpr ( pos == 5) {
        addrBus = bpl5pt & dmaChipMemMask;
        dataBus = _swapWord(*(uint16_t*) (chipMem + addrBus));
        denise.setBpl5Dat( dataBus );
        bpl5pt += 2;
        if constexpr (addMod) bpl5pt += bpl1Mod;
        busUsage = BUS_USAGE_BPL_5;
    } else if constexpr ( pos == 6) {
        addrBus = bpl6pt & dmaChipMemMask;
        dataBus = _swapWord(*(uint16_t*) (chipMem + addrBus));
        denise.setBpl6Dat( dataBus );
        bpl6pt += 2;
        if constexpr (addMod) bpl6pt += bpl2Mod;
        busUsage = BUS_USAGE_BPL_6;
    }

    dmaClock = clock;
}

template<uint8_t pos, bool addMod, bool strobe> auto Agnus::fetchPlaneConflict() -> void {
    if constexpr ( pos == 1) {
        if constexpr (!strobe) {
            dataBus = 0xffff;
            denise.setBpl1Dat(dataBus);
        }
        bpl1pt |= rDmaPtr;
        if constexpr (addMod) bpl1pt += bpl1Mod | rasAdder;
        else bpl1pt += rasAdder;
        rDmaPtr = bpl1pt;
        busUsage = BUS_USAGE_BPL_CONFLICT_REFRESH_1;
    } else if constexpr ( pos == 2) {
        if constexpr (!strobe) {
            dataBus = 0xffff;
            denise.setBpl2Dat(dataBus);
        }
        bpl2pt |= rDmaPtr;
        if constexpr (addMod) bpl2pt += bpl2Mod | rasAdder;
        else bpl2pt += rasAdder;
        rDmaPtr = bpl2pt;
        busUsage = BUS_USAGE_BPL_CONFLICT_REFRESH_2;
    } else if constexpr ( pos == 3) {
        if constexpr (!strobe) {
            dataBus = 0xffff;
            denise.setBpl3Dat(dataBus);
        }
        bpl3pt |= rDmaPtr;
        if constexpr (addMod) bpl3pt += bpl1Mod | rasAdder;
        else bpl3pt += rasAdder;
        rDmaPtr = bpl3pt;
        busUsage = BUS_USAGE_BPL_CONFLICT_REFRESH_3;
    } else if constexpr ( pos == 4) {
        if constexpr (!strobe) {
            dataBus = 0xffff;
            denise.setBpl4Dat(dataBus);
        }
        bpl4pt |= rDmaPtr;
        if constexpr (addMod) bpl4pt += bpl2Mod | rasAdder;
        else bpl4pt += rasAdder;
        rDmaPtr = bpl4pt;
        busUsage = BUS_USAGE_BPL_CONFLICT_REFRESH_4;
    } else if constexpr ( pos == 5) {
        if constexpr (!strobe) {
            dataBus = 0xffff;
            denise.setBpl5Dat(dataBus);
        }
        bpl5pt |= rDmaPtr;
        if constexpr (addMod) bpl5pt += bpl1Mod | rasAdder;
        else bpl5pt += rasAdder;
        rDmaPtr = bpl5pt;
        busUsage = BUS_USAGE_BPL_CONFLICT_REFRESH_5;
    } else if constexpr ( pos == 6) {
        if constexpr (!strobe) {
            dataBus = 0xffff;
            denise.setBpl6Dat(dataBus);
        }
        bpl6pt |= rDmaPtr;
        if constexpr (addMod) bpl6pt += bpl2Mod | rasAdder;
        else bpl6pt += rasAdder;
        rDmaPtr = bpl6pt;
        busUsage = BUS_USAGE_BPL_CONFLICT_REFRESH_6;
    }

    dmaClock = clock;
}

auto Agnus::getSprConflictReg(uint8_t encoded) -> uint16_t {
    uint16_t sprConflictReg = 0x140 + (encoded & 7) * 8;

    if ((encoded & 0x20) == 0)
        sprConflictReg += 4;
    if ((encoded & 0x40) == 0)
        sprConflictReg += 2;

    return sprConflictReg;
}

template<uint8_t pos, bool addMod> auto Agnus::fetchPlaneSprConflict() -> void {
    uint16_t sprReg = getSprConflictReg(sprQueue >> 16);
    uint16_t bplReg = 0x110 + (pos - 1) * 2;
    uint16_t cReg = bplReg & sprReg;
    uint32_t* bplPtr;
    switch(pos) {
        default:
        case 1: bplPtr = &bpl1pt; break;
        case 2: bplPtr = &bpl2pt; break;
        case 3: bplPtr = &bpl3pt; break;
        case 4: bplPtr = &bpl4pt; break;
        case 5: bplPtr = &bpl5pt; break;
        case 6: bplPtr = &bpl6pt; break;
    }

    uint8_t nr = (sprReg - 0x140) >> 3;
    Sprite& spr = sprites[nr];
    uint32_t cPtr = *bplPtr | spr.ptr;
    cPtr &= dmaChipMemMask;
    *bplPtr = cPtr;

    if (cReg < 0x110 || cReg > 0x11a) {
        dmaClock = clock;
        busUsage = BUS_USAGE_BPL_CONFLICT_SPRITE;
        addrBus = cPtr;
        dataBus = _swapWord(*(uint16_t*)(chipMem + cPtr));
        writeCustom(cReg, dataBus, Trigger_Read);
        return;
    }

    spr.ptr = cPtr;
    nr = (cReg - 0x110) / 2;

    switch (nr) {
        default:
        case 0: fetchPlane<1, addMod>(); break;
        case 1: fetchPlane<2, addMod>(); break;
        case 2: fetchPlane<3, addMod>(); break;
        case 3: fetchPlane<4, addMod>(); break;
        case 4: fetchPlane<5, addMod>(); break;
        case 5: fetchPlane<6, addMod>(); break;
    }
}

template<uint8_t slot> auto Agnus::diskDma(bool writeMode) -> void {
    dmaClock = clock;
    bplQueue &= ~0xff; // no BPL fetch
    busUsage = BUS_USAGE_DISK_0 + slot;
    addrBus = dskpt;

    if (writeMode) {
        dataBus = _swapWord(*(uint16_t*) (chipMem + dskpt));
        if (!paula.setDskDat(dataBus))
            return;
    } else {
        uint16_t value;
        if (!paula.dskDatR(slot, value))
            return;

        if (memState)
            memState->trackers[TRACKER_CHIP].remember(dskpt);

        *(uint16_t*)(chipMem + dskpt) = _swapWord(value);
        dataBus = value;
    }

    inactivateOneCycleEvent<true>(Agnus::PTR_DSK_H);

    dskpt += 2;
    dskpt &= dmaChipMemMask;
}

auto Agnus::fakeDiskDma(uint16_t& word) -> void {
    if (memState)
        memState->trackers[TRACKER_CHIP].remember(dskpt);

    *(uint16_t*)(chipMem + dskpt) = _swapWord(word);
    dskpt += 2;
    dskpt &= dmaChipMemMask;
}

auto Agnus::fakeDiskDmaNoTracking(uint16_t word) -> void {
    if (paula.dmaDisk) {
        *(uint16_t*) (chipMem + dskpt) = _swapWord(word);
        dskpt += 2;
        dskpt &= dmaChipMemMask;
    }
}

auto Agnus::fakeDiskDma() -> uint16_t {
    dataBus = _swapWord(*(uint16_t*) (chipMem + dskpt));
    dskpt += 2;
    dskpt &= dmaChipMemMask;
    return dataBus;
}

template<uint8_t nr> auto Agnus::fetchSample(bool reset) -> void {
    AudioDmaChannel& cha = audioDmaChannels[nr];
    addrBus = cha.ptr;

    dataBus = _swapWord(*(uint16_t*) (chipMem + cha.ptr));

    if (reset)
        cha.ptr = cha.ptrLatch;
    else
        cha.ptr += 2;

    cha.ptr &= dmaChipMemMask;

    if constexpr (nr == 0)
        inactivateOneCycleEvent<true>(PTR_AUD_0_H );
    if constexpr (nr == 1)
        inactivateOneCycleEvent<true>(PTR_AUD_1_H );
    if constexpr (nr == 2)
        inactivateOneCycleEvent<true>(PTR_AUD_2_H );
    if constexpr (nr == 3)
        inactivateOneCycleEvent<true>(PTR_AUD_3_H );

    addOneCycleEvent(AUD_DAT0 + nr, dataBus); // put on RGA BUS

    dmaClock = clock;
    bplQueue &= ~0xff; // no BPL fetch
    busUsage = BUS_USAGE_AUDIO_0 + nr;
}

template<uint8_t nr, uint8_t options> inline auto Agnus::fetchSprite() -> void {
    Sprite& spr = sprites[nr];

    constexpr uint8_t target = options & 0xf;
    constexpr uint8_t control = (options >> 4) & 0xf;

    if constexpr (control == 0) {
        addrBus = spr.ptr;
        dataBus = _swapWord(*(uint16_t*) (chipMem + spr.ptr));

        if constexpr (target == 0) {
            addOneCycleEvent(SPR_DATA0 + nr, dataBus);
        } else if constexpr (target == 1) {
            addOneCycleEvent(SPR_DATB0 + nr, dataBus);
        } else if constexpr (target == 2) {
            setSprPos<nr>(dataBus);
        } else if constexpr (target == 3) {
            setSprCtl<nr>(dataBus);
            spr.fetchData = false;
            checkSpriteV<nr, false>();
        }

        dmaClock = clock;
        if (busUsage != BUS_USAGE_BPL_CONFLICT_SPRITE)
            busUsage = BUS_USAGE_SPRITE_1_DATA + 4 * nr + target;
        spr.ptr += 2;
        spr.ptr &= dmaChipMemMask;
    } else if constexpr (control == 1) {
        spr.ptr += 2;
        spr.ptr &= dmaChipMemMask;
        // not allocated -> could conflict with blitter
        setBltConflictThisCycle();
    } else if constexpr (control == 2) {
        if (busUsage != BUS_USAGE_BPL_CONFLICT_SPRITE)
            busUsage = BUS_USAGE_SPRITE_1_DATA + 4 * nr + target;
    }

    if constexpr (!!(target & 2)) {
        if (vBlankEnd || vBlankEndNext) {
            spr.fetchData = false;
            spr.enable = false;
        }
    }
}

template<bool oddCycle1> inline auto Agnus::canCopperUseBus() -> bool {
    if constexpr (oddCycle1) {
        if (bplQueue & 0xff)
            return false; // a higher DMA
    } else {
        if (busUsage != BUS_FREE)
            return false; // a higher DMA
    }

    if (!useCopperDMAForQueue())
        return false;

    return true;
};

template<bool oddCycle1> auto Agnus::allocateCopper() -> bool {
    if (canCopperUseBus<oddCycle1>()) {
        busUsage = BUS_USAGE_COPPER_1;
        return true;
    }
    return false;
}

template<uint8_t slot> auto Agnus::fetchCopperDma(uint32_t adr, uint16_t& result) -> bool {
    if(!canCopperUseBus())
        return false;

    busUsage = BUS_USAGE_COPPER_1 + slot;
    dmaClock = clock;
    addrBus = adr & dmaChipMemMask;

    result = _swapWord(*(uint16_t*)(chipMem + (adr & dmaChipMemMask)));

    dataBus = result;

    return true;
}

auto Agnus::fetchCopperDmaNoBUSCheck(uint32_t adr, uint16_t& result) -> void {

    busUsage = BUS_USAGE_COPPER_1;
    dmaClock = clock;
    addrBus = adr & dmaChipMemMask;

    result = _swapWord(*(uint16_t*)(chipMem + (adr & dmaChipMemMask)));

    dataBus = result;
}

inline auto Agnus::canBlitterUseBus() -> bool {
    if (busUsage != BUS_FREE)
        return false; // a higher DMA

    if (!useBlitterDMAForQueue())
        return false; // blitter get stuck

    if (!blitterNasty() && (countWaitCycles > 2))
        return false; // if blitter has no priority over CPU all wait cycles matter, not only the cycles when blitter can proceed

    return true;
}

auto Agnus::canBlitterUseBusExt() -> bool {
    return canBlitterUseBus();
}

template<uint8_t ptrEvent, bool desc, bool add, bool mod, bool check>
auto Agnus::fetchBlitterDma(uint32_t& adr, uint16_t& result, const int16_t& modVal) -> bool {
    if constexpr (check) {
        if(!canBlitterUseBus())
            return false;
    }

    if (blitterConflict) {
        handleBlitterConflicts<ptrEvent, desc, add, mod, false>(adr, result, modVal);
    } else {
        if constexpr (ptrEvent == Agnus::PTR_BLT_A_H)       busUsage = BUS_USAGE_BLITTER_A;
        else if constexpr (ptrEvent == Agnus::PTR_BLT_B_H)  busUsage = BUS_USAGE_BLITTER_B;
        else if constexpr (ptrEvent == Agnus::PTR_BLT_C_H)  busUsage = BUS_USAGE_BLITTER_C;

        addrBus = adr & dmaChipMemMask;
        result = _swapWord(*(uint16_t*)(chipMem + (adr & dmaChipMemMask)));

        if constexpr (add) {
            if constexpr (desc)  adr += -2;
            else                 adr += +2;
        }
    }

    if constexpr (mod) {
        if constexpr (desc)  adr += -modVal;
        else                 adr += modVal;
    }

    dataBus = result;
    dmaClock = clock;

    inactivateOneCycleEvent<true>(ptrEvent);
    return true;
}

template<bool desc, bool add, bool mod, bool check>
auto Agnus::writeBlitterDma(uint32_t& adr, uint16_t& value, const int16_t& modVal) -> bool {
    if constexpr (check) {
        if(!canBlitterUseBus())
            return false;
    }

    busUsage = BUS_USAGE_BLITTER_D;
    
    if (blitterConflict) {
        handleBlitterConflicts<Agnus::PTR_BLT_D_H, desc, add, mod, true>(adr, value, modVal);
    } else {
        adr &= dmaChipMemMask;
        addrBus = adr;
        if (memState)
            memState->trackers[TRACKER_CHIP].remember(adr);

        *(uint16_t*)(chipMem + adr) = _swapWord(value);

        if constexpr (add) {
            if constexpr (desc)  adr += -2;
            else                 adr += +2;
        }
    }

    if constexpr (mod) {
        if constexpr (desc)  adr += -modVal;
        else                 adr += modVal;
    }

    dataBus = value;
    dmaClock = clock;

    inactivateOneCycleEvent<true>(PTR_BLT_D_H);
    return true;
}

template<uint8_t ptrEvent, bool desc, bool add, bool mod, bool writeMode>
auto Agnus::handleBlitterConflicts(uint32_t& adr, uint16_t& result, const int16_t& modVal) -> void {
    if (copper.state == Copper::Read1Buggy) {
        busUsage = BUS_USAGE_BLITTER_CONFLICT_COPPER;
        adr |= copper.copPtrBefore;
        adr &= dmaChipMemMask;
        addrBus = adr;

        if constexpr (writeMode) {
            if (memState)
                memState->trackers[TRACKER_CHIP].remember(adr);

            *(uint16_t*)(chipMem + adr) = _swapWord(result);
        } else {
            result = _swapWord(*(uint16_t*)(chipMem + adr));
        }

        adr = copper.copPtr;

        if constexpr (mod) {
            if constexpr (desc)  copper.copPtr += -modVal;
            else                 copper.copPtr += modVal;
        }
    } else { // or Sprite DMA was enabled just before a Sprite decision cycle
        busUsage = BUS_USAGE_BLITTER_CONFLICT_SPRITE;
        RapidJob* rJob = getOneCycleEvent(Agnus::END_BLT_CONFLICT);
        if (rJob) {
            uint16_t sprReg = getSprConflictReg(rJob->data);
            uint16_t bltReg = 0;
            if constexpr (ptrEvent == Agnus::PTR_BLT_A_H)       bltReg = 0x74;
            else if constexpr (ptrEvent == Agnus::PTR_BLT_B_H)  bltReg = 0x72;
            else if constexpr (ptrEvent == Agnus::PTR_BLT_C_H)  bltReg = 0x70;

            uint16_t cReg = bltReg & sprReg;
            int nr = (sprReg - 0x140) / 8;
            Sprite& spr = sprites[nr];
            adr |= (spr.ptr - 2); // already incremented
            adr &= dmaChipMemMask;
            addrBus = adr;

            uint16_t _fetch;
            if constexpr (writeMode) {
                if (memState)
                    memState->trackers[TRACKER_CHIP].remember(adr);

                *(uint16_t*)(chipMem + adr) = _swapWord(result);
                _fetch = result;
            } else {
                _fetch = (*(uint16_t*)(chipMem + adr));
                if (cReg == bltReg)
                    result = _fetch;
            }

            spr.ptr = adr + 2;
            writeCustom(cReg, _fetch, Trigger_Read);

            if constexpr (mod) {
                if constexpr (desc)  spr.ptr += -modVal;
                else                 spr.ptr += modVal;
            }
        }

        if constexpr (add) {
            if constexpr (desc)  adr += -2;
            else                 adr += +2;
        }
    }
}

auto Agnus::checkCopperBlitterConflict(uint32_t& ptr) -> bool {
    if (useCopperDMAForQueue() && (((bplQueue >> 16) & 0xff) == 0) ) { // DMAL, Refresh is out of way
        return true;
    }

    return false;
}

}
