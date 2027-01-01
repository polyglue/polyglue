# Native code creates and reads the values of the generated code and calls its functions by their names, and it finds the support the same way.
-keep,includedescriptorclasses class polyglue.support.** { *; }
-keep,includedescriptorclasses class polyglue.example.schedule.** { *; }
-keep,includedescriptorclasses class app.booking.** { *; }

# Kotlin gives native code Unit, its unsigned numbers and its functions.
-keep class kotlin.U* { *; }
-keep class kotlin.jvm.functions.Function* { *; }
