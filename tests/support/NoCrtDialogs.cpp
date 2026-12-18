// Routes debug CRT assertions and aborts to stderr instead of modal dialogs, so a
// failing test run never blocks waiting for a click.

#if defined(_MSC_VER) && defined(_DEBUG)

#include <crtdbg.h>
#include <cstdlib>
#include <initializer_list>

#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

namespace
{
struct NoCrtDialogs
{
    NoCrtDialogs()
    {
        for (const int type : { _CRT_ASSERT, _CRT_ERROR, _CRT_WARN })
        {
            _CrtSetReportMode (type, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
            _CrtSetReportFile (type, _CRTDBG_FILE_STDERR);
        }
        _set_abort_behavior (0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    }
};

const NoCrtDialogs noCrtDialogs;
} // namespace

#endif
