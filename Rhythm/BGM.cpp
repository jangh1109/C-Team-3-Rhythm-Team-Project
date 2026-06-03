#include "BGM.h"
#include <windows.h>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")

void StartBGM()
{
    PlaySound(L"BGM\\ACPU_FREEZE.wav",NULL,SND_FILENAME | SND_ASYNC | SND_LOOP);
}

void StopBGM()
{
    PlaySound(NULL, 0, 0);
}