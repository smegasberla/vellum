/* Minimal, checked-in configuration for the vendored FriBidi 1.0.16 build. */
#ifndef VELLUM_FRIBIDI_CONFIG_H
#define VELLUM_FRIBIDI_CONFIG_H

#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRINGIZE 1
#define STDC_HEADERS 1

#if !defined(_WIN32)
# define HAVE_MEMORY_H 1
# define HAVE_STRINGS_H 1
#endif

#endif /* VELLUM_FRIBIDI_CONFIG_H */
