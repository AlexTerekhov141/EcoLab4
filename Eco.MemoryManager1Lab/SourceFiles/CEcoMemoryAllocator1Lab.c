/*
 * <кодировка символов>
 *   Cyrillic (UTF-8 with signature) - Codepage 65001
 * </кодировка символов>
 *
 * <сводка>
 *   IEcoMemoryAllocator1
 * </сводка>
 *
 * <описание>
 *   Данный исходный код описывает реализацию интерфейсов IEcoMemoryAllocator1
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2016 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */

#include "IEcoSystem1.h"
#include "CEcoMemoryManager1Lab.h"
#include "CEcoMemoryAllocator1Lab.h"

#define ECO_MEM_ALIGN            16ULL
#define ECO_MEM_USED_FLAG        1ULL
#define ECO_MEM_SIZE_MASK        (~ECO_MEM_USED_FLAG)
#define ECO_MEM_OVERHEAD         (sizeof(uint64_t) + sizeof(uint64_t))
#define ECO_MEM_MIN_BLOCK        (ECO_MEM_OVERHEAD + ECO_MEM_ALIGN)

static uint64_t EcoAlignUp(uint64_t v, uint64_t a) {
    return (v + (a - 1)) & ~(a - 1);
}

static uint64_t EcoHdrGetSize(const uint64_t* hdr) {
    return (*hdr) & ECO_MEM_SIZE_MASK;
}

static bool_t EcoHdrIsUsed(const uint64_t* hdr) {
    return ((*hdr) & ECO_MEM_USED_FLAG) ? 1 : 0;
}

static void EcoWriteBlock(uint64_t* hdr, uint64_t blockSize, bool_t used) {
    uint64_t v = (blockSize & ECO_MEM_SIZE_MASK) | (used ? ECO_MEM_USED_FLAG : 0);
    uint64_t* ftr = (uint64_t*)((uint8_t*)hdr + blockSize - sizeof(uint64_t));
    *hdr = v;
    *ftr = v;
}

static uint64_t* EcoNextHdr(CEcoMemoryManager1Lab_623E1838* pCMe, uint64_t* hdr) {
    uint8_t* next = (uint8_t*)hdr + EcoHdrGetSize(hdr);
    if (next >= (uint8_t*)pCMe->m_pHeapEnd) {
        return 0;
    }
    return (uint64_t*)next;
}

static uint64_t* EcoPrevHdr(CEcoMemoryManager1Lab_623E1838* pCMe, uint64_t* hdr) {
    uint8_t* h = (uint8_t*)hdr;
    if (h <= (uint8_t*)pCMe->m_pHeapStart + sizeof(uint64_t)) {
        return 0;
    }
    uint64_t* prevFtr = (uint64_t*)(h - sizeof(uint64_t));
    uint64_t prevSize = (*prevFtr) & ECO_MEM_SIZE_MASK;
    if (prevSize == 0 || prevSize > (uint64_t)(h - (uint8_t*)pCMe->m_pHeapStart)) {
        return 0;
    }
    return (uint64_t*)(h - prevSize);
}

static uint64_t EcoPayloadSizeFromBlock(uint64_t blockSize) {
    if (blockSize <= ECO_MEM_OVERHEAD) {
        return 0;
    }
    return blockSize - ECO_MEM_OVERHEAD;
}


/*
 *
 * <сводка>
 *   Функция QueryInterface
 * </сводка>
 *
 * <описание>
 *   Функция QueryInterface для интерфейса IEcoMemoryAllocator1
 * </описание>
 *
 */
int16_t ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_QueryInterface(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ const UGUID* riid, /* out */ voidptr_t* ppv) {
    CEcoMemoryManager1Lab_623E1838* pCMe = (CEcoMemoryManager1Lab_623E1838*)((uint64_t)me - sizeof(voidptr_t));

    if (me == 0 || ppv == 0) {
        return ERR_ECO_POINTER;
    }

    if ( IsEqualUGUID(riid, &IID_IEcoMemoryManager1) ) {
        *ppv = &pCMe->m_pVTblIMgr;
        pCMe->m_pVTblIMgr->AddRef((IEcoMemoryManager1*)pCMe);
    }
    else if ( IsEqualUGUID(riid, &IID_IEcoMemoryAllocator1) ) {
        *ppv = &pCMe->m_pVTblIMem;
        pCMe->m_pVTblIMgr->AddRef((IEcoMemoryManager1*)pCMe);
    }
    else if ( IsEqualUGUID(riid, &IID_IEcoVirtualMemory1) ) {
        *ppv = &pCMe->m_pVTblIVirtual;
        pCMe->m_pVTblIMgr->AddRef((IEcoMemoryManager1*)pCMe);
    }
    else if ( IsEqualUGUID(riid, &IID_IEcoUnknown) ) {
        *ppv = &pCMe->m_pVTblIMgr;
        pCMe->m_pVTblIMgr->AddRef((IEcoMemoryManager1*)pCMe);
    }
    else {
        *ppv = 0;
        return ERR_ECO_NOINTERFACE;
    }

    return ERR_ECO_SUCCESES;
}

/*
 *
 * <сводка>
 *   Функция AddRef
 * </сводка>
 *
 * <описание>
 *   Функция AddRef для интерфейса IEcoMemoryAllocator1
 * </описание>
 *
 */
uint32_t ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_AddRef(/* in */ IEcoMemoryAllocator1Ptr_t me) {
    CEcoMemoryManager1Lab_623E1838* pCMe = (CEcoMemoryManager1Lab_623E1838*)((uint64_t)me - sizeof(voidptr_t));

    if (me == 0 ) {
        return -1;
    }

    return atomicincrement_int32_t(&pCMe->m_cRef);
}

/*
 *
 * <сводка>
 *   Функция Release
 * </сводка>
 *
 * <описание>
 *   Функция Release для интерфейса IEcoMemoryAllocator1
 * </описание>
 *
 */
uint32_t ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_Release(/* in */ IEcoMemoryAllocator1Ptr_t me) {
    CEcoMemoryManager1Lab_623E1838* pCMe = (CEcoMemoryManager1Lab_623E1838*)((uint64_t)me - sizeof(voidptr_t));

    if (me == 0 ) {
        return -1;
    }

    /* Уменьшение счетчика ссылок на компонент */
    atomicdecrement_int32_t(&pCMe->m_cRef);

    /* В случае обнуления счетчика, освобождение данных экземпляра */
    if ( pCMe->m_cRef == 0 ) {
        deleteCEcoMemoryManager1Lab_623E1838((IEcoMemoryManager1*)pCMe);
        return 0;
    }
    return pCMe->m_cRef;
}

/*
 *
 * <сводка>
 *   Функция Alloc
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
void* ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_Alloc(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ uint32_t size) {
    CEcoMemoryManager1Lab_623E1838* pCMe = (CEcoMemoryManager1Lab_623E1838*)((uint64_t)me - sizeof(voidptr_t));
    uint64_t req = 0;
    uint64_t total = 0;
    uint64_t* best = 0;
    uint64_t bestSize = 0xFFFFFFFFFFFFFFFFULL;
    uint64_t* hdr = 0;

    if (me == 0 || size == 0) {
        return 0;
    }
    if (pCMe->m_pHeapStart == 0 || pCMe->m_pHeapEnd == 0) {
        return 0;
    }

    req = EcoAlignUp((uint64_t)size, ECO_MEM_ALIGN);
    total = req + ECO_MEM_OVERHEAD;
    total = EcoAlignUp(total, ECO_MEM_ALIGN);
    if (total < ECO_MEM_MIN_BLOCK) {
        total = ECO_MEM_MIN_BLOCK;
    }

    hdr = (uint64_t*)pCMe->m_pHeapStart;
    while ((uint8_t*)hdr < (uint8_t*)pCMe->m_pHeapEnd) {
        uint64_t bsz = EcoHdrGetSize(hdr);
        if (bsz == 0) {
            break;
        }
        if (!EcoHdrIsUsed(hdr) && bsz >= total && bsz < bestSize) {
            best = hdr;
            bestSize = bsz;
            if (bsz == total) {
                break;
            }
        }
        hdr = (uint64_t*)((uint8_t*)hdr + bsz);
    }

    if (best == 0) {
        return 0;
    }

    if (bestSize >= total + ECO_MEM_MIN_BLOCK) {
        uint64_t remain = bestSize - total;
        uint64_t* next = (uint64_t*)((uint8_t*)best + total);
        EcoWriteBlock(best, total, 1);
        EcoWriteBlock(next, remain, 0);
        pCMe->m_iAllocSize += (uint32_t)total;
    }
    else {
        EcoWriteBlock(best, bestSize, 1);
        pCMe->m_iAllocSize += (uint32_t)bestSize;
    }

    pCMe->m_iBlockNum += 1;
    return (void*)((uint8_t*)best + sizeof(uint64_t));

}

/*
 *
 * <сводка>
 *   Функция Free
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
void ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_Free(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ voidptr_t pv) {
    CEcoMemoryManager1Lab_623E1838* pCMe = (CEcoMemoryManager1Lab_623E1838*)((uint64_t)me - sizeof(voidptr_t));
    uint64_t* hdr = 0;
    uint64_t bsz = 0;

    if (me == 0 || pv == 0) {
        return;
    }
    if (pCMe->m_pHeapStart == 0 || pCMe->m_pHeapEnd == 0) {
        return;
    }

    hdr = (uint64_t*)((uint8_t*)pv - sizeof(uint64_t));
    if ((uint8_t*)hdr < (uint8_t*)pCMe->m_pHeapStart || (uint8_t*)hdr >= (uint8_t*)pCMe->m_pHeapEnd) {
        return;
    }

    bsz = EcoHdrGetSize(hdr);
    if (bsz == 0 || (uint8_t*)hdr + bsz > (uint8_t*)pCMe->m_pHeapEnd) {
        return;
    }

    if (!EcoHdrIsUsed(hdr)) {
        return; /* double free */
    }

    /* пометить свободным */
    EcoWriteBlock(hdr, bsz, 0);
    if (pCMe->m_iAllocSize >= (uint32_t)bsz) {
        pCMe->m_iAllocSize -= (uint32_t)bsz;
    }
    if (pCMe->m_iBlockNum > 0) {
        pCMe->m_iBlockNum -= 1;
    }

    {
        uint64_t* next = EcoNextHdr(pCMe, hdr);
        if (next != 0 && !EcoHdrIsUsed(next)) {
            uint64_t nsz = EcoHdrGetSize(next);
            EcoWriteBlock(hdr, bsz + nsz, 0);
            bsz += nsz;
        }
    }

    {
        uint64_t* prev = EcoPrevHdr(pCMe, hdr);
        if (prev != 0 && !EcoHdrIsUsed(prev)) {
            uint64_t psz = EcoHdrGetSize(prev);
            EcoWriteBlock(prev, psz + bsz, 0);
        }
    }
}

/*
 *
 * <сводка>
 *   Функция Realloc
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
void* ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_Realloc(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ voidptr_t pv, /* in */ uint32_t size) {
    uint32_t oldSize = 0;
    voidptr_t pvNew = 0;
    uint32_t copySize = 0;

    if (me == 0) {
        return 0;
    }
    if (pv == 0) {
        return CEcoMemoryAllocator1Lab_623E1838_Alloc(me, size);
    }
    if (size == 0) {
        CEcoMemoryAllocator1Lab_623E1838_Free(me, pv);
        return 0;
    }

    oldSize = CEcoMemoryAllocator1Lab_623E1838_RetrieveSize(me, pv);
    if (oldSize >= size) {
        return pv; /* без сжатия */
    }

    pvNew = CEcoMemoryAllocator1Lab_623E1838_Alloc(me, size);
    if (pvNew == 0) {
        return 0;
    }
    copySize = oldSize;
    if (copySize > size) {
        copySize = size;
    }
    CEcoMemoryAllocator1Lab_623E1838_Copy(me, pvNew, pv, copySize);
    CEcoMemoryAllocator1Lab_623E1838_Free(me, pv);
    return pvNew;
}

/*
 *
 * <сводка>
 *   Функция Copy
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
void* ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_Copy(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ voidptr_t pvDst, /* in */ voidptr_t pvSrc, /* in */ uint32_t size) {
    uint8_t* d = (uint8_t*)pvDst;
    const uint8_t* s = (const uint8_t*)pvSrc;
    uint32_t i = 0;

    if (me == 0 || pvDst == 0 || pvSrc == 0) {
        return 0;
    }
    for (i = 0; i < size; ++i) {
        d[i] = s[i];
    }
    return pvDst;
}

/*
 *
 * <сводка>
 *   Функция Fill
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
void* ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_Fill(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ voidptr_t pvDst, /* in */ char_t Fill, /* in */ uint32_t size) {
    uint8_t* d = (uint8_t*)pvDst;
    uint32_t i = 0;
    uint8_t v = (uint8_t)Fill;

    if (me == 0 || pvDst == 0) {
        return 0;
    }
    for (i = 0; i < size; ++i) {
        d[i] = v;
    }
    return pvDst;
}

/*
 *
 * <сводка>
 *   Функция Compare
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
int16_t ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_Compare(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ voidptr_t pv1, /* in */ voidptr_t pv2, /* in */ uint32_t size) {
    const uint8_t* a = (const uint8_t*)pv1;
    const uint8_t* b = (const uint8_t*)pv2;
    uint32_t i = 0;

    if (me == 0 || pv1 == 0 || pv2 == 0) {
        return 0;
    }
    for (i = 0; i < size; ++i) {
        if (a[i] != b[i]) {
            return (a[i] < b[i]) ? -1 : 1;
        }
    }
    return 0;
}

/*
 *
 * <сводка>
 *   Функция RetrieveSize
 * </сводка>
 *
 * <описание>
 *   Возвращает размер полезной области (payload) выделенного блока
 * </описание>
 *
 */
uint32_t ECOCALLMETHOD CEcoMemoryAllocator1Lab_623E1838_RetrieveSize(/* in */ IEcoMemoryAllocator1Ptr_t me, /* in */ voidptr_t pv) {
    CEcoMemoryManager1Lab_623E1838* pCMe = (CEcoMemoryManager1Lab_623E1838*)((uint64_t)me - sizeof(voidptr_t));
    uint64_t* hdr = 0;
    uint64_t bsz = 0;

    if (me == 0 || pv == 0) {
        return 0;
    }
    if (pCMe->m_pHeapStart == 0 || pCMe->m_pHeapEnd == 0) {
        return 0;
    }
    hdr = (uint64_t*)((uint8_t*)pv - sizeof(uint64_t));
    if ((uint8_t*)hdr < (uint8_t*)pCMe->m_pHeapStart || (uint8_t*)hdr >= (uint8_t*)pCMe->m_pHeapEnd) {
        return 0;
    }
    bsz = EcoHdrGetSize(hdr);
    if (bsz == 0) {
        return 0;
    }
    return (uint32_t)EcoPayloadSizeFromBlock(bsz);
}
