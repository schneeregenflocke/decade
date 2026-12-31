find_package(GTest REQUIRED)

add_executable(decade_tests
	main.cpp
	common/test_third_party_licenses.cpp
	domain/test_date.cpp
	domain/test_date_period.cpp
	domain/test_locale_format.cpp
	domain/test_locale_config_store.cpp
	domain/test_random_date_entries.cpp
	domain/test_reentry_guard.cpp
	domain/test_date_category_store.cpp
	domain/test_font_config_store.cpp
	domain/test_page_setup_store.cpp
	domain/test_png_export_config.cpp
	domain/test_project_content.cpp
	domain/test_png_export_config_store.cpp
	domain/test_title_config_store.cpp
	domain/test_shape_configuration_store.cpp
	domain/test_calendar_config.cpp
	domain/test_timeline_projection.cpp
	domain/test_date_entry_store.cpp
	domain/test_date_entry_list.cpp
	domain/test_text_edit_buffer.cpp
	infrastructure/test_font_lookup.cpp
	infrastructure/persistence/scoped_file_size_limit.cpp
	infrastructure/persistence/test_csv_io.cpp
	infrastructure/persistence/test_file_access.cpp
	infrastructure/persistence/test_iso_date.cpp
	infrastructure/persistence/test_project_io.cpp
	infrastructure/persistence/test_value_serialization.cpp
	application/calendar/test_bar_sections.cpp
	application/calendar/test_calendar_layout.cpp
	application/calendar/test_date_entry_editor.cpp
	application/calendar/test_page_geometry.cpp
	application/calendar/test_timeline_geometry.cpp
	application/calendar/test_title_text_editor.cpp
	application/calendar/test_scene_snapshot_builder.cpp
	application/calendar/test_interaction_controller.cpp
	application/burst_recorder.cpp
	application/test_csv_exchange.cpp
	application/test_delivery_order.cpp
	application/test_png_write_job.cpp
	application/test_program.cpp
	application/test_project_document.cpp
	application/test_runtime_options.cpp
	application/test_startup_script.cpp
	application/test_unsaved_changes.cpp
	presentation/test_categories_panel.cpp
	presentation/test_date_panel.cpp
	presentation/test_scene_tree_panel.cpp
	presentation/test_selection_panel.cpp
	presentation/test_shape_panel.cpp
	presentation/test_calendar_panel.cpp
	presentation/test_csv_panel.cpp
	presentation/test_random_panel.cpp
	presentation/test_font_panel.cpp
	presentation/test_input_limits.cpp
	presentation/test_locale_panel.cpp
	presentation/test_open_edit.cpp
	presentation/test_page_panel.cpp
	presentation/test_png_export_panel.cpp
	presentation/test_main_menu.cpp
	presentation/test_main_window.cpp
	presentation/test_gl_canvas.cpp
	presentation/test_gui_script.cpp
	presentation/test_gui_script_runner.cpp
	presentation/test_text_copy_menu.cpp
	presentation/test_window_screenshot.cpp
)

set_target_properties(decade_tests PROPERTIES CXX_EXTENSIONS OFF)
set_target_properties(decade_tests PROPERTIES AUTOMOC ON)

target_link_libraries(decade_tests PRIVATE decade_components GTest::gtest)

# epoxy #errors out if Qt's qopengl.h claimed __gl_h_ first, and source order
# cannot settle it because clang-format sorts the includes. AGENTS.md, "OpenGL
# under Qt".
target_compile_options(decade_tests PRIVATE -include epoxy/gl.h)

# Less strict than the executable — tests trade off some warning hygiene for
# brevity (e.g. literal integer narrowing in EXPECT_EQ arguments).
target_compile_options(decade_tests PRIVATE -Wall -Wextra -Wpedantic)

# test_program.cpp starts the finished program.
add_dependencies(decade_tests decade)
target_compile_definitions(decade_tests PRIVATE
	DECADE_PROGRAM="$<TARGET_FILE:decade>"
	DECADE_EXAMPLES="${CMAKE_SOURCE_DIR}/examples"
)

include(GoogleTest)

# One process per test tells the tests apart. Where a start costs seconds, as it
# does under Valgrind, a number of shards spreads them over so many processes.
set(DECADE_TEST_SHARDS 0 CACHE STRING "Processes to spread the tests over; 0: one per test")
if(DECADE_TEST_SHARDS EQUAL 0)
	gtest_discover_tests(decade_tests)
else()
	math(EXPR last_shard "${DECADE_TEST_SHARDS} - 1")
	foreach(shard RANGE ${last_shard})
		add_test(NAME shard_${shard} COMMAND decade_tests)
		set_tests_properties(shard_${shard} PROPERTIES
			ENVIRONMENT "GTEST_TOTAL_SHARDS=${DECADE_TEST_SHARDS};GTEST_SHARD_INDEX=${shard}")
	endforeach()
endif()
