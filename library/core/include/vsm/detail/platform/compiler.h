// NOLINTBEGIN(modernize-macro-to-enum)

#ifndef vsm_compiler_clang
#	define vsm_compiler_clang 0
#endif

#ifndef vsm_compiler_msvc
#	define vsm_compiler_msvc 0
#endif

#ifndef vsm_compiler_gcc
#	define vsm_compiler_gcc 0
#endif

#ifndef vsm_compiler_gnu
#	define vsm_compiler_gnu 0
#endif

#ifndef vsm_microsoft_abi
#	define vsm_microsoft_abi 0
#endif

#ifndef vsm_gnu_diagnostic
#	define vsm_gnu_diagnostic(...)
#endif

#ifndef vsm_clang_diagnostic
#	define vsm_clang_diagnostic(...)
#endif

#ifndef vsm_gcc_diagnostic
#	define vsm_gcc_diagnostic(...)
#endif

#ifndef vsm_msvc_warning
#	define vsm_msvc_warning(...)
#endif

#ifndef vsm_likely
#	define vsm_likely(...) (__VA_ARGS__)
#endif

#ifndef vsm_unlikely
#	define vsm_unlikely(...) (__VA_ARGS__)
#endif

#ifndef vsm_analysis_assume
#	define vsm_analysis_assume(...) ((__VA_ARGS__) ? (void)0 : vsm_unreachable())
#endif

#ifndef vsm_optimize_assume
#	define vsm_optimize_assume(...) ((void)0)
#endif

#ifndef vsm_unreachable
#	define vsm_unreachable() ((void)0)
#endif

#ifndef vsm_restrict
#	define vsm_restrict __restrict
#endif

#ifndef vsm_empty_bases
#	define vsm_empty_bases
#endif

#ifndef vsm_compiler_preview
#	define vsm_compiler_preview 0
#endif

#ifndef vsm_static_analyzer
#	define vsm_static_analyzer 0
#endif

#ifndef vsm_has_builtin
#	ifdef __has_builtin
#		define vsm_has_builtin __has_builtin
#	else
#		define vsm_has_builtin(builtin) 0
#	endif
#endif

// NOLINTEND(modernize-macro-to-enum)
