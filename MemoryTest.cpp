#include <iostream>

#include "Base.h"

int main()
{
    MD_Init();
    auto* md = MD_Get();

    Array<u64> array = {};
    CreateArray(&array, 1);
    PushArray(&array, (u64)5);
    PushArray(&array, (u64)15);
    PushArray(&array, (u64)25);

    std::cout << array[0] << ", " << array[1] << ", " << array[2] << "\n";
    array[124] = 124;

    ReleaseArray(&array);

    Arena a1 = {};
    CreateArena(&a1, 1);

    int* t1 = (int*)_PushArena(&a1, PAGE_SIZE, true);
    int* t2 = (int*)_PushArena(&a1, 4, true);

    *t1 = 5;
    *t2 = 10;

    _PopArena(&a1, 2);
    _PopArena(&a1, 10);

    ReleaseArena(&a1);

    Arena arena = {};
    CreateArena(&arena, 1);

    Arena arena2 = {};
    CreateArena(&arena2, 2);

    Arena arena3 = {};
    CreateArena(&arena3, 1);

    ReleaseArena(&arena2);
    FreeList<i32> fl = {};
    fl.arena = &arena;

    FreeListItem<i32>* item1 = AllocFreeList(&fl);
    FreeListItem<i32>* item2 = AllocFreeList(&fl);
    FreeListItem<i32>* item3 = AllocFreeList(&fl);
    FreeListItem<i32>* item4 = AllocFreeList(&fl);

    item1->value = 100;
    item2->value = 200;
    item3->value = 300;
    item4->value = 400;

    ReleaseFreeList(&fl, item1);
    ReleaseFreeList(&fl, item2);
    /*item1 = nullptr;
    item2 = nullptr;*/

    FreeListItem<i32>* item5 = AllocFreeList(&fl);
    FreeListItem<i32>* item6 = AllocFreeList(&fl);
    item5->value = 500;
    item6->value = 600;

    ReleaseArena(&arena);

    Arena arena_test = {};
    CreateArena(&arena_test, 2);
    int* abc = (int*)_PushArena(&arena_test, PAGE_SIZE * 2, true);
    _PushArena(&arena_test, PAGE_SIZE, true);
    _PushArena(&arena_test, 2000, true);
    _PushArena(&arena3, PAGE_SIZE, true);
    _PushArena(&arena3, 100, true);

    Array<u32> array2 = {};
    CreateArray(&array2, 1);

    ReleaseArena(&arena3);

    for (int i = 0; i < 1500; i++)
    {
        PushArray(&array2, (u32)i);
    }

    MD_PrintArenas();
    MD_PrintArena(&arena_test);

    _PopArena(&arena_test, PAGE_SIZE);
    _PopArena(&arena_test, 7800);

    MD_PrintArena(&arena_test);
    MD_PrintArenas();
    return 0;
}
