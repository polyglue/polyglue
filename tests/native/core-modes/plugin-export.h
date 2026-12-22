#ifndef POLYGLUE_CORE_MODES_PLUGIN_EXPORT_H
#define POLYGLUE_CORE_MODES_PLUGIN_EXPORT_H

#if defined(_WIN32)
#define POLYGLUE_PLUGIN_EXPORT __declspec(dllexport)
#else
#define POLYGLUE_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

#endif
