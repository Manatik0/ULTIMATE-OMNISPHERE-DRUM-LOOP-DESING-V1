cmake_minimum_required(VERSION 3.22)
project(Ocho VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

juce_add_plugin(Ocho
    COMPANY_NAME "Manuel"
    PLUGIN_MANUFACTURER_CODE Mnel
    PLUGIN_CODE Ocho
    PRODUCT_NAME "Ultimate Omni Drum Design"
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Drum
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Ocho PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Arrastre.cpp
    Source/Captura.cpp
    Source/Reparto.cpp
    Source/Sonidos.cpp)

target_compile_definitions(Ocho PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

juce_add_binary_data(OchoDatos SOURCES Resources/generos.json)

target_link_libraries(Ocho
    PRIVATE OchoDatos
            juce::juce_audio_utils
            juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)

# El que va en los canales del Mixer y le pasa su audio al de arriba. Igual que con el otro,
# sus códigos y su nombre no se cambian nunca.
juce_add_plugin(OmniAudio
    COMPANY_NAME "Manuel"
    PLUGIN_MANUFACTURER_CODE Mnel
    PLUGIN_CODE OdAu
    PRODUCT_NAME "Omni Drum Audio"
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Tools
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(OmniAudio PRIVATE Source/Puente.cpp)
target_compile_definitions(OmniAudio PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(OmniAudio
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)

# Host de consola que prueba el VST3 ya compilado.
juce_add_console_app(OchoHost)
target_sources(OchoHost PRIVATE Tests/Host.cpp)
target_compile_definitions(OchoHost PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_link_libraries(OchoHost
    PRIVATE juce::juce_audio_processors
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
if(MSVC)
    target_compile_options(OchoHost PRIVATE /utf-8)
    target_compile_options(Ocho PUBLIC /utf-8)
    target_compile_options(OmniAudio PUBLIC /utf-8)
endif()

# Pruebas del motor, sin JUCE.
add_executable(OchoPruebas Tests/Motor.cpp)
if(MSVC)
    target_compile_options(OchoPruebas PRIVATE /utf-8 /W4 /WX)
endif()

# Prueba el plugin por dentro y toma fotos de la ventana.
add_executable(OchoProcesador Tests/Procesador.cpp)
target_link_libraries(OchoProcesador PRIVATE Ocho)
target_include_directories(OchoProcesador PRIVATE $<TARGET_PROPERTY:Ocho,INCLUDE_DIRECTORIES>)
target_compile_definitions(OchoProcesador PRIVATE $<TARGET_PROPERTY:Ocho,COMPILE_DEFINITIONS>)
