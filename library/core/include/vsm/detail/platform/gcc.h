#include <vsm/detail/platform/gnu.h>

#define vsm_gcc_version vsm_compiler_version(__GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__)

#define vsm_gnu_diagnostic(...) vsm_detail_gnu_diagnostic(GCC, __VA_ARGS__)
#define vsm_gcc_diagnostic(...) vsm_detail_gnu_diagnostic(GCC, __VA_ARGS__)
