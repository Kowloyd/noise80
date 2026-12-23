# ---- DSP and engine: no JUCE ----
foreach(program IN ITEMS
    "noise80_dsp_tests|DspTests.cpp"
    "noise80_engine_tests|EngineTests.cpp"
    "noise80_effects_tests|EffectsTests.cpp"
    "noise80_preset_tests|PresetTests.cpp"
    "noise80_preset_demo|RenderPresets.cpp"
    "noise80_demo|RenderDemo.cpp"
    "noise80_engine_demo|RenderEngineDemo.cpp")
  string(REPLACE "|" ";" parts "${program}")
  list(GET parts 0 name)
  list(GET parts 1 source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE noise80_dsp)
endforeach()

foreach(group noise color tonal sculpting filter envelopes lfo matrix realtime)
  add_test(NAME dsp_${group} COMMAND noise80_dsp_tests ${group})
endforeach()
foreach(group voices layers expression ring realtime)
  add_test(NAME engine_${group} COMMAND noise80_engine_tests ${group})
endforeach()
foreach(group units chain parameters)
  add_test(NAME effects_${group} COMMAND noise80_effects_tests ${group} "${CMAKE_CURRENT_SOURCE_DIR}/parameter_ids.txt")
endforeach()
foreach(group bank random sound)
  add_test(NAME presets_${group} COMMAND noise80_preset_tests ${group})
endforeach()

# ---- Plugin ----
if(NOISE80_BUILD_PLUGIN)
  # The processor on its own, compiled directly into the test.
  juce_add_console_app(noise80_plugin_tests PRODUCT_NAME "noise80_plugin_tests")
  target_sources(noise80_plugin_tests PRIVATE PluginTests.cpp ${NOISE80_PLUGIN_SOURCES})
  target_compile_definitions(noise80_plugin_tests PRIVATE ${NOISE80_JUCE_DEFINITIONS})
  target_link_libraries(noise80_plugin_tests PRIVATE noise80_dsp juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
  add_test(NAME plugin_processor COMMAND noise80_plugin_tests)

  # The finished VST3 loaded from disk, the way a DAW does it.
  juce_add_console_app(noise80_host_test PRODUCT_NAME "noise80_host_test")
  target_sources(noise80_host_test PRIVATE HostTest.cpp)
  target_compile_definitions(noise80_host_test PRIVATE ${NOISE80_JUCE_DEFINITIONS} JUCE_PLUGINHOST_VST3=1)
  target_link_libraries(noise80_host_test PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  add_dependencies(noise80_host_test NOISE80_VST3)
  get_target_property(noise80_vst3 NOISE80_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
  add_test(NAME plugin_vst3_host COMMAND noise80_host_test "${noise80_vst3}")
endif()
