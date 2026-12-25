#include "foobar2000/version.h"

#include <foobar2000/SDK/foobar2000-lite.h>
#include <foobar2000/SDK/componentversion.h>

DECLARE_COMPONENT_VERSION("Segno", segno_version,
    "Makes foobar2000 a player for Segno, a self-hosted music server.\n\n"
    "Copyright 2026 The Segno Authors\n"
    "Apache License 2.0\n"
    "https://github.com/segno-app/foobar2000-segno");

VALIDATE_COMPONENT_FILENAME("foo_segno.dll");
