macro(fluxion_configure_linker project_name)
  set(fluxion_USER_LINKER_OPTION
    "DEFAULT"
      CACHE STRING "Linker to be used")
    set(fluxion_USER_LINKER_OPTION_VALUES "DEFAULT" "SYSTEM" "LLD" "GOLD" "BFD" "MOLD" "SOLD" "APPLE_CLASSIC" "MSVC")
  set_property(CACHE fluxion_USER_LINKER_OPTION PROPERTY STRINGS ${fluxion_USER_LINKER_OPTION_VALUES})
  list(
    FIND
    fluxion_USER_LINKER_OPTION_VALUES
    ${fluxion_USER_LINKER_OPTION}
    fluxion_USER_LINKER_OPTION_INDEX)

  if(${fluxion_USER_LINKER_OPTION_INDEX} EQUAL -1)
    message(
      STATUS
        "Using custom linker: '${fluxion_USER_LINKER_OPTION}', explicitly supported entries are ${fluxion_USER_LINKER_OPTION_VALUES}")
  endif()

  set_target_properties(${project_name} PROPERTIES LINKER_TYPE "${fluxion_USER_LINKER_OPTION}")
endmacro()
