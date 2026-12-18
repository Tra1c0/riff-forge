// Routes MSVC debug CRT reports (asserts, errors, warnings) to stderr instead of modal
// dialogs, so a failing check in a test runner never blocks an unattended run.
#if defined(_MSC_VER) && defined(_DEBUG)

#include <crtdbg.h>
#include <cstdlib>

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
        const int types[] { _CRT_ASSERT, _CRT_ERROR, _CRT_WARN };
        for (const int type : types)
        {
            _CrtSetReportMode (type, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
            _CrtSetReportFile (type, _CRTDBG_FILE_STDERR);
        }
        _set_abort_behavior (0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    }
};

const NoCrtDialogs noCrtDialogs;
}

#endif
