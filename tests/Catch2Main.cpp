// All test files are included in the executable via the Glob in CMakeLists.txt

#include "juce_gui_basics/juce_gui_basics.h"
#include <catch2/catch_session.hpp>

#if JUCE_LINUX
extern "C" int juce_gtkWebkitMain (int argc, const char* const* argv);
#endif

int main (int argc, char* argv[])
{
#if JUCE_LINUX
    // The editor tests open a WebView, whose WebKitGTK child JUCE starts by running this
    // executable again with this flag (EditorBurst.cpp).
    if (argc >= 2 && juce::String (argv[1]) == "--juce-gtkwebkitfork-child")
        return juce_gtkWebkitMain (argc, argv);
#endif

    // This lets us use JUCE's MessageManager without leaking.
    // PluginProcessor might need this if you use the APVTS for example.
    // You'll also need it for tests that rely on juce::Graphics, juce::Timer, etc.
    // It's nicer DX when placed here vs. manually in Catch2 SECTIONs
    juce::ScopedJuceInitialiser_GUI gui;

    const int result = Catch::Session().run (argc, argv);

    return result;
}
#include <catch2/catch_test_macros.hpp>
