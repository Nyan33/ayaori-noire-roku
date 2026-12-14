/* SPDX-License-Identifier: AGPL-3.0-only */
#include "sdk/ayeditor.h"
#include <ayplug_v2.h>
#include <stddef.h>

_Static_assert(AY_ABI_V2 == 2 && AY_EDITOR_ABI_V1 == 1, "ABI revision");
_Static_assert(sizeof(void*) == 8 && sizeof(AyEvent) == 32, "64-bit AyPlug 2");
_Static_assert(sizeof(AyKeysV1) == 16 && offsetof(AyKeysV1, last) == 12, "command range");
_Static_assert(sizeof(AyTelemetryV1) == 32 && offsetof(AyTelemetryV1, capture) == 24, "telemetry");
_Static_assert(sizeof(AyEditorHostV1) == 64 && offsetof(AyEditorHostV1, asset) == 48, "host callbacks");
_Static_assert(sizeof(AyEditorV1) == 64 && offsetof(AyEditorV1, destroy) == 56, "editor operations");

int main(void) {
    return AY_METER_MAX_V1 != 256;
}
