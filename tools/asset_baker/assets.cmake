function(stopwatch_bake_assets target python main_dir)
    set(tools "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(output_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/stopwatch_assets")
    set(images
        alarm_icon go_home_guide icon_badge icon_bat_lightning icon_clock icon_fft icon_imu
        icon_indicator_left icon_indicator_right icon_lucky_wheel icon_setup icon_stopwatch
        icon_watch_face icon_fluidbox
        watch_face/classic/classic_hour_hand watch_face/classic/classic_minute_hand
        watch_face/classic/classic_second_hand)
    foreach(digit RANGE 0 9)
        list(APPEND images watch_face/big_number/big_number_${digit})
    endforeach()

    target_include_directories(${target} PRIVATE "${output_dir}" "${main_dir}/assets/fonts")
    foreach(asset IN LISTS images)
        get_filename_component(name "${asset}" NAME)
        set(input "${main_dir}/assets/images/${asset}.pam")
        set(output "${output_dir}/${name}.h")
        add_custom_command(
            OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}"
            COMMAND "${python}" "${tools}/bake_image.py" "${input}" "${output}" ${ARGN}
            DEPENDS "${input}" "${tools}/bake_image.py"
            VERBATIM
        )
        target_sources(${target} PRIVATE "${output}")
    endforeach()

    set(dial "${output_dir}/classic_dial.h")
    add_custom_command(
        OUTPUT "${dial}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}"
        COMMAND "${python}" "${tools}/bake_classic_dial.py" "${dial}" ${ARGN}
        DEPENDS "${tools}/bake_classic_dial.py"
        VERBATIM
    )
    target_sources(${target} PRIVATE "${dial}")
endfunction()
