// Test hook PHG_TEST_TOUR=FIRST:COUNT:FRAME[:SEED[:STOP]] (crash hunt, see tools/uitest/tour.sh): from FRAME, for each map
// FIRST..FIRST+COUNT-1, stands in front of every object / sign of the map and presses mostly A, with some random
// directions and B (SEED 0: presses nothing and stays there), until the field is idle again. Test aid only: it plays on whatever save copy it was given.
#include <stdio.h>
#include "map_events_internal.h"

#define TOUR_STOPS 24
static int sTourMap = -1, sTourEnd, sTourStop, sTourStops, sTourBusy, sTourAge;
static u16 sTourX[TOUR_STOPS], sTourZ[TOUR_STOPS];
static u32 sTourRng;
static int sTourFirstStop;

static u32 PcTour_Random(void) {
    sTourRng ^= sTourRng << 13;
    sTourRng ^= sTourRng >> 17;
    sTourRng ^= sTourRng << 5;
    return sTourRng >> 4;
}

static void PcTour_AddStop(u32 x, u32 z) {
    if (sTourStops < TOUR_STOPS) {
        sTourX[sTourStops] = x;
        sTourZ[sTourStops++] = z;
    }
}

static void PcTour_LoadStops(u32 mapId) {
    FieldSystem tmp = *sFieldSysPtr;
    tmp.mapEvents = NULL;
    Field_AllocateMapEvents(&tmp, HEAP_ID_FIELD2);
    Field_InitMapEvents(&tmp, mapId);
    MapEvents *ev = tmp.mapEvents;
    sTourStops = 0;
    for (u32 i = 0; i < ev->num_warp_events && i < 2; i++) {
        PcTour_AddStop(ev->warp_events[i].x, ev->warp_events[i].z);
    }
    for (u32 i = 0; i < ev->num_object_events && i < 16; i++) {
        PcTour_AddStop(ev->object_events[i].x, ev->object_events[i].z + 1);
    }
    for (u32 i = 0; i < ev->num_bg_events && i < 6; i++) {
        PcTour_AddStop(ev->bg_events[i].x, ev->bg_events[i].z + 1);
    }
    Field_FreeMapEvents(&tmp);
}

// Leaks over many map changes: the tasks alive (count, and the most repeated function) and the free memory of the lasting heaps.
static void PcTour_LogLeaks(void) {
    void *best = NULL;
    int most = 0;
    for (SysTask *t = gSystem.mainTaskQueue->headSentinel.next; t != &gSystem.mainTaskQueue->headSentinel; t = t->next) {
        int n = 0;
        for (SysTask *u = gSystem.mainTaskQueue->headSentinel.next; u != &gSystem.mainTaskQueue->headSentinel; u = u->next) {
            n += u->func == t->func;
        }
        if (n > most) {
            most = n;
            best = (void *)t->func;
        }
    }
    pc_log("tour: leaks tasks %u (%d x %p) free %u %u %u", (unsigned)gSystem.mainTaskQueue->activeCount, most, best,
        (unsigned)HeapExp_FndGetTotalFreeSize(HEAP_ID_DEFAULT), (unsigned)HeapExp_FndGetTotalFreeSize(HEAP_ID_3), (unsigned)HeapExp_FndGetTotalFreeSize(HEAP_ID_FIELD2));
}

// PHG_TEST_APP=N with PHG_TEST_TOUR=MAP:1:FRAME:0: after the first warp, opens a screen played by touch.
// 0..3 Unown puzzles, 4 scratch cards, 5 Vs. Recorder
static BOOL PcTourTask_App(TaskManager *taskman) {
    u32 *state = TaskManager_GetStatePtr(taskman);
    FieldSystem *fieldSystem = TaskManager_GetFieldSystem(taskman);
    int app = atoi(getenv("PHG_TEST_APP"));
    switch ((*state)++) {
    case 0:
        CallTask_LeaveOverworld(taskman);
        break;
    case 1:
        pc_log("test app %d: open", app);
        if (app < 4) {
            AlphPuzzle_LaunchApp(fieldSystem, app);
        } else if (app == 4) {
            ScratchOffCards_LaunchApp(fieldSystem, HEAP_ID_FIELD2);
        } else {
            VsRecorder_LaunchApp(fieldSystem, NULL);
        }
        break;
    case 2:
        if (FieldSystem_ApplicationIsRunning(fieldSystem)) {
            (*state)--;
        }
        break;
    case 3:
        pc_log("test app %d: closed", app);
        CallTask_RestoreOverworld(taskman);
        break;
    default:
        return TRUE;
    }
    return FALSE;
}

static BOOL PcTourTask_Warp(TaskManager *taskman) {
    u32 *state = TaskManager_GetStatePtr(taskman);
    if (*state == 0) {
        *state = 1;
        CallTask_ScriptWarp(taskman, sTourMap, -1, sTourX[sTourStop], sTourZ[sTourStop], DIR_NORTH);
        return FALSE;
    }
    return TRUE;
}

// One frame of the tour; returns the pad buttons to hold (DS bits). *done: the tour is over.
u16 pc_test_tour(u32 frame, BOOL *done) {
    static u32 from;
    static u16 keys;
    *done = FALSE;
    if (sTourMap < 0) {
        unsigned first = 0, count = 0, at = 0, seed = 1, stop = 0;
        sscanf(getenv("PHG_TEST_TOUR"), "%u:%u:%u:%u:%u", &first, &count, &at, &seed, &stop);
        sTourMap = first;
        sTourEnd = first + count;
        from = at;
        sTourRng = seed ? seed * 2654435761u + first + 1 : 0;
        sTourStop = -1;
        sTourFirstStop = stop;
    }
    if (frame < from || sFieldSysPtr == NULL) {
        return 0;
    }
    BOOL idle = pc_test_field_idle();
    sTourAge++;
    sTourBusy = idle ? 0 : sTourBusy + 1;
    if (idle && (sTourStop < 0 || (sTourAge > 260 && sTourRng != 0))) {
        if (sTourStop >= 0) {
            sTourStop++;
        }
        while (sTourStop < 0 || sTourStop >= sTourStops) {
            if (sTourStop >= 0) {
                sTourMap++;
            }
            if (sTourMap >= sTourEnd) {
                *done = TRUE;
                return 0;
            }
            PcTour_LoadStops(sTourMap);
            sTourStop = sTourFirstStop;
            sTourFirstStop = 0;
        }
        pc_log("tour: map %d stop %d/%d (%u, %u) frame %u", sTourMap, sTourStop, sTourStops, sTourX[sTourStop], sTourZ[sTourStop], (unsigned)frame);
        PcTour_LogLeaks();
        FieldSystem_CreateTask(sFieldSysPtr, PcTourTask_Warp, NULL);
        sTourAge = 0;
        return 0;
    }
    if (sTourBusy == 5000) {
        pc_log("tour: STUCK map %d stop %d frame %u", sTourMap, sTourStop, (unsigned)frame);
        *done = TRUE;
        return 0;
    }
    if (getenv("PHG_TEST_TOUR_QUIET") != NULL && sTourStop >= 0 && sTourBusy < 200) {   // map changes only
        return 0;
    }
    static BOOL sAppDone;
    if (idle && sTourAge > 60 && !sAppDone && getenv("PHG_TEST_APP") != NULL) {
        sAppDone = TRUE;
        FieldSystem_CreateTask(sFieldSysPtr, PcTourTask_App, NULL);
        return 0;
    }
    if (sTourRng == 0) {   // SEED 0: only the warps, the input script plays
        return 0;
    }
    if (frame % 12 == 0) {
        static const u16 dirs[4] = { PAD_KEY_UP, PAD_KEY_DOWN, PAD_KEY_LEFT, PAD_KEY_RIGHT };
        u32 r = PcTour_Random() % 100;
        u32 b = sTourBusy > 1500 ? 45 : 12;   // long menus: leave them
        keys = r < b ? PAD_BUTTON_B : r < b + 14 ? dirs[PcTour_Random() & 3] : r < b + 16 ? PAD_BUTTON_START : PAD_BUTTON_A;
        if (sTourAge < 100 && !idle) {
            keys = 0;
        }
    }
    return frame % 12 < 5 ? keys : 0;
}
