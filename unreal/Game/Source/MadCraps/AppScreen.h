#pragma once
#include "CoreMinimal.h"
class UTexture2D;
// The BETMAN TV Android app, mirrored from a headless emulator's shared video memory.
namespace AppScreen {
bool Available();              // emulator installed on this Mac
void Start();                  // boots it in the background
void Tick(float Dt);           // copies the newest frame into the texture
UTexture2D* Texture();         // null until the first frame arrives
void Sound(bool On);
void Key(int Code);            // one Android remote-control key press
}
