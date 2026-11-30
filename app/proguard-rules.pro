# R8 full mode is enabled in gradle.properties. Keep only the pieces that
# cannot be reached by static analysis.

# JNI symbols are resolved by the exact Java class and method names.
-keep class com.tkleisas.michanisma.Native { *; }
-keepclasseswithmembernames,includedescriptorclasses class * {
    native <methods>;
}

# Android instantiates the activity from the manifest.
-keep class com.tkleisas.michanisma.MainActivity { *; }

# Keep useful crash locations without keeping the source file name.
-keepattributes SourceFile,LineNumberTable
-renamesourcefileattribute SourceFile

-allowaccessmodification
-dontwarn org.jetbrains.annotations.**
