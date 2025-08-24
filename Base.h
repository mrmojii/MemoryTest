#pragma once

#include <iostream>
#include "windows.h"

using u64 = uint64_t;
using u32 = uint32_t;
using u8 = uint8_t;
using i32 = int32_t;
using i64 = int64_t;
using i8 = int8_t;
using f32 = float;
using f64 = double;

const u64 PAGE_SIZE = 4096;

struct Arena
{
    u64 size;
    u64 commited;
    u64 used;
    u8* memory;
    Arena* nextArena;
};

template <typename T>
struct Array
{
    T* value;
    Arena arena;
    u32 size;

    T& operator[](u32 index)
    {
        // TODO: make sure we can fetch the value from the arena->nextArena
        if (index >= size)
            std::cout << "[WARNING]: accessing array index that is outside of the array size\n";
        return value[index];
    }
};

template <typename T>
struct FreeListItem
{
    FreeListItem<T>* next;
    T value;
};

template <typename T>
struct FreeList
{
    Arena* arena;
    FreeListItem<T>* freeList;
};

struct MD_MemoryDebugger
{
    Arena arena;
    FreeList<Arena*> arenas;
    Array<Arena*> data;
    u64 amount;
    bool init = false;
};

MD_MemoryDebugger* MD_Get();
u8* MD_FindArena(Arena* arena, u32* outIndex);

template <typename T>
void PushArray(Array<T>* array, T value);

template <typename T>
void ReleaseFreeList(FreeList<T>* fl, FreeListItem<T>* item);

template <typename T>
FreeListItem<T>* AllocFreeList(FreeList<T>* fl);

void ReleaseArena(Arena* arena);

void CreateArena(Arena* arena, u64 pages)
{
    MD_MemoryDebugger* md = MD_Get();
    if (md->init)
    {
        FreeListItem<Arena*>* md_arena = AllocFreeList(&md->arenas);
        u8* memory_begin = md->arenas.arena->memory;
        u8* memory_pos = (u8*)md_arena;
        u32 memory_diff = memory_pos - memory_begin;
        u32 memory_index = memory_diff / sizeof(FreeListItem<Arena*>);
        md_arena->value = arena;
        md->amount++;

        if (memory_index + 1 > md->data.size)
        {
            PushArray(&md->data, md_arena->value);
        }
        else
        {
            md->data[memory_index] = md_arena->value;
        }
    }
    arena->size = pages * PAGE_SIZE;
    arena->commited = PAGE_SIZE;
    arena->used = 0;
    arena->memory = (u8*)VirtualAlloc(NULL, pages * PAGE_SIZE, MEM_RESERVE, PAGE_NOACCESS);
    arena->memory = (u8*)VirtualAlloc(arena->memory, PAGE_SIZE, MEM_COMMIT, PAGE_READWRITE);
    arena->nextArena = 0;
}

void* _PushArena(Arena* arena, u64 size, bool zero)
{
    if (arena->commited - arena->used < size)
    {
        if (arena->size - arena->used < size)
        {
            if (!arena->nextArena)
            {
                arena->nextArena = (Arena*)malloc(sizeof(Arena));
                CreateArena(arena->nextArena, 1);
            }

            return _PushArena(arena->nextArena, size, zero);
        }

        arena->memory = (u8*)VirtualAlloc(arena->memory, arena->commited + PAGE_SIZE, MEM_COMMIT, PAGE_READWRITE);
        arena->commited += PAGE_SIZE;
    }

    u64 cursor = arena->used;
    arena->used += size;

    if (zero)
        memset(arena->memory + cursor, 0, size);

    return arena->memory + cursor;
}

u64 _PopArena(Arena* arena, u64 size)
{
    if (arena->nextArena)
    {
        size = _PopArena(arena->nextArena, size);
        if (size != 0)
        {
            ReleaseArena(arena->nextArena);
            free(arena->nextArena);
            arena->nextArena = 0;
        }
        else
        {
            return 0;
        }
    }

    u64 leftover = 0;
    if (arena->used < size)
    {
        leftover = size - arena->used;
        size = arena->used;
    }

    arena->used -= size;

    u64 commitedPages = arena->commited / PAGE_SIZE;
    u64 usedPages = arena->used / PAGE_SIZE + 1;

    if (commitedPages > usedPages)
    {
        VirtualFree(arena->memory + ((commitedPages - 1) * PAGE_SIZE), PAGE_SIZE, MEM_DECOMMIT);
        arena->commited -= PAGE_SIZE;
    }

    return leftover;
}

void ReleaseArena(Arena* arena)
{
    auto* md = MD_Get();
    u32 memory_index = 0;
    u8* memory_pos = MD_FindArena(arena, &memory_index);
    if (memory_pos)
    {
        FreeListItem<Arena*>* _arena = (FreeListItem<Arena*>*)(memory_pos);
        ReleaseFreeList(&md->arenas, _arena);
        md->amount--;

        md->data[memory_index] = 0;
    }
    

    if (arena->nextArena)
        ReleaseArena(arena->nextArena);

    VirtualFree(arena->memory, 0, MEM_RELEASE);
    arena->memory = 0;
    arena->commited = 0;
    arena->used = 0;
    arena->size = 0;
    arena->nextArena = 0;
}

#define PushArena(arena, type) (type*)_PushArena(arena, sizeof(type), true)
#define PushFixedArray(arena, count, type) (type*)_PushArena(arena, count * sizeof(type), true);

#define PopArena(arena, type) _PopArena(arena, sizeof(type))



template <typename T>
void CreateArray(Array<T>* array, u64 pages)
{
    CreateArena(&array->arena, pages);
    array->value = PushArena(&array->arena, T);
    PopArena(&array->arena, T);
    array->size = 0;
}

template <typename T>
void PushArray(Array<T>* array, T value)
{
    T* v = PushArena(&array->arena, T);
    *v = value;
    array->size++;
    //array->value[array->size++] = value;
}

template <typename T>
void ReleaseArray(Array<T>* array)
{
    ReleaseArena(&array->arena);
    array->value = 0;
    array->size = 0;
}

template <typename T>
FreeListItem<T>* AllocFreeList(FreeList<T>* fl)
{
    FreeListItem<T>* returnValue = fl->freeList;

    if (returnValue)
    {
        fl->freeList = fl->freeList->next;
        *returnValue = {};
    }
    else
    {
        returnValue = PushArena(fl->arena, FreeListItem<T>);
    }

    return returnValue;
}

template <typename T>
void ReleaseFreeList(FreeList<T>* fl, FreeListItem<T>* item)
{
    item->next = fl->freeList;
    fl->freeList = item;
}


// MD stands for MemoryDebugger


MD_MemoryDebugger* MD_Get()
{
    static MD_MemoryDebugger md;
    return &md;
}

void MD_Init()
{
    MD_MemoryDebugger* md = MD_Get();

    CreateArray(&md->data, 1);
    CreateArena(&md->arena, 1);
    md->arenas.arena = &md->arena;
    md->init = true;
}

u8* MD_FindArena(Arena* arena, u32* outIndex)
{
    MD_MemoryDebugger* md = MD_Get();

    u8* pointer = md->arenas.arena->memory;
    u64 step = 0;
    *outIndex = 0;

    while (true)
    {
        FreeListItem<Arena*>* _arena = (FreeListItem<Arena*>*)(pointer + step);
        if (_arena->value == arena)
            return pointer + step;

        *outIndex = *outIndex + 1;
        step += sizeof(FreeListItem<Arena*>);
        if (step > 1000) // TODO: find another way
            return 0;
    }

    return 0;
}

void MD_PrintArenas()
{
    auto* md = MD_Get();

    std::cout << "===== MD_PRINT_ARENAS =====\n";
    for (u32 i = 0; i < md->data.size; i++)
    {
        if (!md->data[i])
            continue;

        std::cout << "[" << i << "] " << md->data[i] << ": size=" << md->data[i]->size << "; commited=" << md->data[i]->commited << "; used=" << md->data[i]->used << "; nextArena=" << (md->data[i]->nextArena ? md->data[i]->nextArena : 0) << "\n";
    }
}

void MD_PrintArena(Arena* _arena)
{
    if (!_arena)
        return;
    std::cout << "===== MD_ARENA_INFO =====\n";

    i32 parts = 50;

    Arena* arena = _arena;

    while (arena)
    {

        f32 used = (f32)arena->used / (f32)arena->size;
        f32 commited = ((f32)arena->commited / (f32)arena->size) - used;
        f32 all = 1.0f - commited - used;

        i32 used_i32 = (i32)(used * parts);
        i32 commited_i32 = (i32)(commited * parts);
        i32 all_i32 = (i32)(all * parts);

        std::cout << arena << ": [";
        for (int i = 0; i < used_i32; i++)
        {
            std::cout << "#";
        }

        for (int i = 0; i < commited_i32; i++)
        {
            std::cout << "*";
        }

        for (int i = 0; i < all_i32; i++)
        {
            std::cout << ":";
        }

        std::cout << "]\n";

        arena = arena->nextArena;
    }
}