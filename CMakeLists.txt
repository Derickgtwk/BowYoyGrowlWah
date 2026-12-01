cmake_minimum_required(VERSION 3.22)
# Sem "LANGUAGES": o padrão (C + C++) é necessário porque o JUCE compila alguns
# arquivos .c; restringir a CXX causa "Missing variable is: CMAKE_C_COMPILE_OBJECT".
project(BowYoyGrowlWah VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: runtime do C++ embutido -> o usuário não precisa instalar o VC++ Redistributable
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---- JUCE (baixado automaticamente na primeira configuração) -----------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6          # pode trocar por uma versão 8.x mais nova
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# ---- Plugin ------------------------------------------------------------------
juce_add_plugin(BowYoyGrowlWah
    COMPANY_NAME                "derickgtwk"    # nome do desenvolvedor mostrado na DAW
    BUNDLE_ID                   com.BowWowDSP.BowYoyGrowlWah  # mantido: não muda a identidade do plugin
    PRODUCT_NAME                "Bow-Yoy Growl-Wah"
    PLUGIN_MANUFACTURER_CODE    Bwdp          # 4 caracteres, ao menos 1 maiúscula
    PLUGIN_CODE                 Byyp          # 4 caracteres, ao menos 1 maiúscula
    FORMATS                     VST3
    VST3_CATEGORIES             Fx Filter
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE)        # copie o .vst3 manualmente (veja README)

target_sources(BowYoyGrowlWah PRIVATE
    Source/BowWowCircuit.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/PedalGraphics.h
    Source/PedalGraphics.cpp)

# Fonte script do logotipo (Sacramento, SIL OFL 1.1 - veja Resources/fonts/LICENSE-Sacramento.txt)
juce_add_binary_data(BowYoyGrowlWahData
    SOURCES Resources/fonts/Sacramento-Regular.ttf)

target_compile_definitions(BowYoyGrowlWah PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BowYoyGrowlWah
    PRIVATE
        BowYoyGrowlWahData
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
