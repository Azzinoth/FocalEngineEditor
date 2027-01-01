cmake_minimum_required(VERSION 3.10)

set(BUILD_TYPE "Debug and Release" CACHE STRING "Choose Build type")
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CONFIGURATION_TYPES Debug Release)

add_definitions(-DUNICODE)
add_definitions(-D_UNICODE)

# set the project name
project(FocalEngineEditor)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(FOCAL_ENGINE_EDITOR_ENABLE_TESTS "Enable tests" OFF)
set(FOCAL_ENGINE_EDITOR_MAIN "" CACHE FILEPATH "Source file to build the editor with instead of main.cpp")

set(TEST_SOURCE_FILES)

# Set compiler flags based on USE_STATIC_RUNTIME
if(MSVC)
    # Disable C4251 warning
    add_compile_options(/wd4251)

    if(USE_STATIC_RUNTIME)
        set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MTd")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MT")
		set(VISUAL_NODE_SYSTEM_USE_STATIC_RUNTIME ON CACHE BOOL "Use static runtime (/MT) instead of dynamic (/MD) for VisualNodeSystem" FORCE)
		set(FE_SCENE_GRAPH_UI_USE_STATIC_RUNTIME ON CACHE BOOL "Use static runtime (/MT) instead of dynamic (/MD) for FESceneGraphUI" FORCE)
    else()
        set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MDd")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MD")
		set(VISUAL_NODE_SYSTEM_USE_STATIC_RUNTIME OFF CACHE BOOL "Use static runtime (/MT) instead of dynamic (/MD) for VisualNodeSystem" FORCE)
		set(FE_SCENE_GRAPH_UI_USE_STATIC_RUNTIME OFF CACHE BOOL "Use static runtime (/MT) instead of dynamic (/MD) for FESceneGraphUI" FORCE)
    endif()

    # Always add /MP for multi-processor compilation
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /MP")
endif()

set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /ZI /W3 /Od /JMC /sdl /FC /D IMGUI_IMPL_OPENGL_LOADER_GLEW /D WIN32 /D _WINDOWS /D _DEBUG /D FE_DEBUG_ENABLED")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /W3 /Gy /sdl /D IMGUI_IMPL_OPENGL_LOADER_GLEW /D NDEBUG /D WIN32 /D _WINDOWS")

# Turn on the ability to create folders to organize projects (.vcproj)
# It creates "CMakePredefinedTargets" folder by default and adds CMake
# defined projects like INSTALL.vcproj and ZERO_CHECK.vcproj
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Editor should be built with these options
set(BUILD_SHARED_LIBS ON CACHE BOOL "Build FEBasicApplication as a shared library" FORCE)
set(USE_STATIC_RUNTIME OFF CACHE BOOL "Use static runtime (/MT) instead of dynamic (/MD)" FORCE)

# Set up Visual node system
set(DEAR_IMGUI_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/FEBasicApplication/ThirdParty/imgui CACHE PATH "Path to Dear ImGui directory." FORCE)
if(BUILD_SHARED_LIBS)
	set(VISUAL_NODE_SYSTEM_BUILD_SHARED_LIBS ON CACHE BOOL "Build VisualNodeSystem as a shared library" FORCE)
	set(FE_SCENE_GRAPH_UI_BUILD_SHARED_LIBS ON CACHE BOOL "Build FESceneGraphUI as a shared library" FORCE)
	# Set options for VisualNodeSystem
	set(VISUAL_NODE_SYSTEM_USE_EXTERNAL_IMGUI ON CACHE BOOL "Use external ImGui from FEBasicApplication" FORCE)
	set(EXTERNAL_IMGUI_LIBRARY FEBasicApplication CACHE FILEPATH "Path to external ImGui library" FORCE)
	# Options for FESceneGraphUI
	set(FE_SCENE_GRAPH_UI_USE_EXTERNAL_IMGUI ON CACHE BOOL "Link against an external ImGui library instead of vendoring sources" FORCE)

    if(USE_STATIC_RUNTIME)
        message(WARNING "Building a shared library with static runtime is uncommon and may lead to issues.")
        set(VISUAL_NODE_SYSTEM_GLFW_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/FEBasicApplication/ThirdParty/GLFW/lib/x64/glfw3_mt.lib CACHE PATH "Path to GLFW library." FORCE)
    else()
        set(VISUAL_NODE_SYSTEM_GLFW_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/FEBasicApplication/ThirdParty/GLFW/lib/x64/glfw3dll.lib CACHE PATH "Path to GLFW library." FORCE)
    endif()

    set(VISUAL_NODE_SYSTEM_GLFW_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/FEBasicApplication/ThirdParty/ CACHE PATH "Path to GLFW include directory.")
else()
	set(VISUAL_NODE_SYSTEM_BUILD_SHARED_LIBS OFF CACHE BOOL "Build VisualNodeSystem as a shared library" FORCE)
	set(FE_SCENE_GRAPH_UI_BUILD_SHARED_LIBS OFF CACHE BOOL "Build FESceneGraphUI as a shared library" FORCE)
	
    if(USE_STATIC_RUNTIME)
        set(VISUAL_NODE_SYSTEM_GLFW_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/FEBasicApplication/ThirdParty/GLFW/lib/x64/glfw3_mt.lib CACHE PATH "Path to GLFW library." FORCE)
    else()
        set(VISUAL_NODE_SYSTEM_GLFW_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/FEBasicApplication/ThirdParty/GLFW/lib/x64/glfw3.lib CACHE PATH "Path to GLFW library." FORCE)
    endif()
endif()

if(NOT TARGET VisualNodeSystem)
	add_subdirectory(SubSystems/NodeSystem/VisualNodeSystem)
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/PluginSystem/FEPlugins.cmake)
fe_optional_plugin(CurlPlugin REPOSITORY Azzinoth/CurlPlugin VERSION 1.0.2 SHA256 d93200b9898e4dae82402e8e0d19e83e1c4949865f6958c872e727d1cdb0dae4 RESULT_VARIABLE CURL_PLUGIN_INSTALLED)

if(NOT TARGET FocalEngine)
	add_subdirectory(SubSystems/FocalEngine)
endif()

if(NOT TARGET FESceneGraphUI)
	set(FE_SCENE_GRAPH_UI_WITH_FOCAL_BACKEND ON CACHE BOOL "" FORCE)
    add_subdirectory(SubSystems/FESceneGraphUI)
endif()

if(USE_STATIC_RUNTIME)
    # Add standard FocalEngine native scripts
    # TODO: This should be done in the FocalEngine project, or make it simpler to add it user projects
    file(GLOB Unpacked_NativeScript_e1ff1a0e-000b-5f87-9b08-dcec07635c17_SRC
	    "SubSystems/FocalEngine/Resources/UserScriptsData/ExtractedScriptModules/e1ff1a0e-000b-5f87-9b08-dcec07635c17/FirstScript.h"
	    "SubSystems/FocalEngine/Resources/UserScriptsData/ExtractedScriptModules/e1ff1a0e-000b-5f87-9b08-dcec07635c17/FirstScript.cpp"
    )
endif()

# Extract the relative path of the engine folder
file(RELATIVE_PATH RELATIVE_PATH_TO_ENGINE_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}" "${ENGINE_FOLDER}")
file(RELATIVE_PATH RELATIVE_PATH_TO_ENGINE_BINARY_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}" "${ENGINE_BINARY_FOLDER}")
# We need to re-configure the Config.h file for the engine
# This is necessary for any project that will include FocalEngine
# to make sure that the engine can find its dependencies
set(ENGINE_FOLDER "${RELATIVE_PATH_TO_ENGINE_FOLDER}")
set(ENGINE_BINARY_FOLDER "${RELATIVE_PATH_TO_ENGINE_BINARY_FOLDER}")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${ENGINE_FOLDER}/ResourceManager/Config.h.in ${CMAKE_CURRENT_SOURCE_DIR}/${ENGINE_FOLDER}/ResourceManager/Config.h @ONLY)

# *************** EDITOR ***************

set(EDITOR_SOURCE_FILES "")
if(NOT FOCAL_ENGINE_EDITOR_ENABLE_TESTS)
	if(FOCAL_ENGINE_EDITOR_MAIN)
		list(APPEND EDITOR_SOURCE_FILES "${FOCAL_ENGINE_EDITOR_MAIN}")
	else()
		list(APPEND EDITOR_SOURCE_FILES "main.cpp")
	endif()
endif()
list(APPEND EDITOR_SOURCE_FILES
	"FEEditor.cpp"
	"FEEditor.h"
	"FEEditorStyle.h"
	"FEEditorCubeTextureRenderer.cpp"
	"FEEditorCubeTextureRenderer.h"
	"FEEditorShadowMapRenderer.cpp"
	"FEEditorShadowMapRenderer.h"
	"FEEditorDragAndDropManager.cpp"
	"FEEditorDragAndDropManager.h"
	"FEEditorGizmoManager.cpp"
	"FEEditorGizmoManager.h"
	"FEEditorGridManager.cpp"
	"FEEditorGridManager.h"
	"FEEditorHaloSelectionEffect.cpp"
	"FEEditorHaloSelectionEffect.h"
	"FEEditorPreviewManager.cpp"
	"FEEditorPreviewManager.h"
	"FEEditorResourceIDs.h"
	"FEEditorSceneIconManager.cpp"
	"FEEditorSceneIconManager.h"
	"FEEditorSelectedObject.cpp"
	"FEEditorSelectedObject.h"
	"FEEditorVirtualFileSystem.cpp"
	"FEEditorVirtualFileSystem.h"
	"FEEditorScriptingSystem.cpp"
	"FEEditorScriptingSystem.h"
	"FEProjectBuildSystem.cpp"
	"FEProjectBuildSystem.h"
)

if(USE_STATIC_RUNTIME)
	list(APPEND EDITOR_SOURCE_FILES
		${Unpacked_NativeScript_e1ff1a0e-000b-5f87-9b08-dcec07635c17_SRC}
	)
endif()

file(GLOB ProjectManagement_SRC
	"SubSystems/ProjectManagement/FEProjectManager.cpp"
	"SubSystems/ProjectManagement/FEProjectManagerUI.cpp"
	"SubSystems/ProjectManagement/FEProjectManager.h"
	"SubSystems/ProjectManagement/FEProjectInfo.cpp"
	"SubSystems/ProjectManagement/FEProjectInfo.h"
	"SubSystems/ProjectManagement/FEProjectExampleBrowser.cpp"
	"SubSystems/ProjectManagement/FEProjectExampleBrowser.h"
	"SubSystems/ProjectManagement/FEProject.cpp"
	"SubSystems/ProjectManagement/FEProject.h"
)

file(GLOB Network_SRC
	"SubSystems/Network/FECurlPlugin.h"
	"SubSystems/Network/FEDownloadManager.cpp"
	"SubSystems/Network/FEDownloadManager.h"
	"SubSystems/Network/FEGitHubClient.cpp"
	"SubSystems/Network/FEGitHubClient.h"
	"SubSystems/Network/FEGitHubRepositoryList.cpp"
	"SubSystems/Network/FEGitHubRepositoryList.h"
)

file(GLOB PluginSystem_SRC
	"SubSystems/PluginSystem/FEEditorAPI.h"
	"SubSystems/PluginSystem/FEEditorAPIImplementation.cpp"
	"SubSystems/PluginSystem/FEEditorAPIImplementation.h"
	"SubSystems/PluginSystem/FEEditorPluginManager.cpp"
	"SubSystems/PluginSystem/FEEditorPluginManager.h"
	"SubSystems/PluginSystem/FEPluginBrowser.cpp"
	"SubSystems/PluginSystem/FEPluginBrowser.h"
)

file(GLOB FEDearImguiWrapper_SRC
	"FEDearImguiWrapper/FEDearImguiWrapper.cpp"
	"FEDearImguiWrapper/FEDearImguiWrapper.h"
)

file(GLOB FESceneGraphUI_SRC
	"SubSystems/FESceneGraphUI/FocalEngineBackend.cpp"
	"SubSystems/FESceneGraphUI/FocalEngineBackend.h"
)

file(GLOB SceneWindow_SRC
	"EditorWindows/SceneWindow/FEEditorSceneWindow.h"
	"EditorWindows/SceneWindow/FEEditorSceneWindow.cpp"
	"EditorWindows/SceneWindow/FEAssetViewWindow.h"
	"EditorWindows/SceneWindow/FEAssetViewWindow.cpp"
	"EditorWindows/SceneWindow/FEEditorSceneWindowManager.h"
	"EditorWindows/SceneWindow/FEEditorSceneWindowManager.cpp"
)

file(GLOB EditorWindows_SRC
	"EditorWindows/CurveAndGradientEditorWidgets.cpp"
	"EditorWindows/CurveAndGradientEditorWidgets.h"
	"EditorWindows/DeletePopups.cpp"
	"EditorWindows/DeletePopups.h"
	"EditorWindows/GameModelEditorWindow.cpp"
	"EditorWindows/GameModelEditorWindow.h"
	"EditorWindows/MaterialEditorWindow.cpp"
	"EditorWindows/MaterialEditorWindow.h"
	"EditorWindows/ParticleEffectEditorWindow.cpp"
	"EditorWindows/ParticleEffectEditorWindow.h"
	"EditorWindows/MeshViewWindow.cpp"
	"EditorWindows/MeshViewWindow.h"
	"EditorWindows/GizmosSettingsWindow.h"
	"EditorWindows/GizmosSettingsWindow.cpp"
	"EditorWindows/CombineChannelsToTexturePopUp.cpp"
	"EditorWindows/CombineChannelsToTexturePopUp.h"
	"EditorWindows/ProjectWasModifiedPopUp.cpp"
	"EditorWindows/ProjectWasModifiedPopUp.h"
	"EditorWindows/SelectPopups.cpp"
	"EditorWindows/SelectPopups.h"
	"EditorWindows/ShaderEditorWindow.cpp"
	"EditorWindows/ShaderEditorWindow.h"
	"EditorWindows/ResizeTexturePopup.cpp"
	"EditorWindows/ResizeTexturePopup.h"
	"EditorWindows/PrefabEditorManager.cpp"
	"EditorWindows/PrefabEditorManager.h"
	"EditorWindows/DebugTextureViewWindow.cpp"
	"EditorWindows/DebugTextureViewWindow.h"
	"EditorWindows/TextureViewWindow.cpp"
	"EditorWindows/TextureViewWindow.h"
	"EditorWindows/CubeTextureViewWindow.cpp"
	"EditorWindows/CubeTextureViewWindow.h"
	"EditorWindows/ShadowMapWindow.cpp"
	"EditorWindows/ShadowMapWindow.h"
	"EditorWindows/VolumetricTextureViewWindow.cpp"
	"EditorWindows/VolumetricTextureViewWindow.h"
	"EditorWindows/SceneGraphWindow.cpp"
	"EditorWindows/SceneGraphWindow.h"
	"EditorWindows/InspectorWindow.cpp"
	"EditorWindows/InspectorWindow.h"
	"EditorWindows/VolumeTransferFunctionWidget.cpp"
	"EditorWindows/VolumeTransferFunctionWidget.h"
	"EditorWindows/ContentBrowserWindow.cpp"
	"EditorWindows/ContentBrowserWindow.h"
	"EditorWindows/PluginsWindow.cpp"
	"EditorWindows/PluginsWindow.h"
)

file(GLOB Editor_Materials_SRC
	"Resources/Materials/FE_CubeTextureView_FS.glsl"
	"Resources/Materials/FE_ShadowMapSceneColors_FS.glsl"
	"Resources/Materials/FE_ShadowMapView_FS.glsl"
	"Resources/Materials/FE_EditorGrid_FS.glsl"
	"Resources/Materials/FE_EditorGrid_VS.glsl"
	"Resources/Materials/FE_HaloDrawObject_FS.glsl"
	"Resources/Materials/FE_HaloDrawObject_INSTANCED_VS.glsl"
	"Resources/Materials/FE_HaloDrawObject_VS.glsl"
	"Resources/Materials/FE_HaloSelectionEffect_FS.glsl"
	"Resources/Materials/FE_MeshPreview_FS.glsl"
	"Resources/Materials/FE_MeshPreview_VS.glsl"
	"Resources/Materials/FE_MeshView_FS.glsl"
	"Resources/Materials/FE_MeshView_VS.glsl"
	"Resources/Materials/FE_PixelAccurateSelection_FS.glsl"
	"Resources/Materials/FE_PixelAccurateSelection_INSTANCED_VS.glsl"
	"Resources/Materials/FE_PixelAccurateSelection_VS.glsl"
	"Resources/Materials/FE_SceneIcon_FS.glsl"
	"Resources/Materials/FE_SceneIcon_INSTANCED_VS.glsl"
)

file(GLOB VisualNodeSystem_CustomNodes_SRC
	"SubSystems/NodeSystem/CustomNodes/FEEditorStandardNodes.h"
	"SubSystems/NodeSystem/CustomNodes/FEEditorMaterialNode.cpp"
	"SubSystems/NodeSystem/CustomNodes/FEEditorMaterialNode.h"
	"SubSystems/NodeSystem/CustomNodes/FEEditorFloatSourceNode.cpp"
	"SubSystems/NodeSystem/CustomNodes/FEEditorFloatSourceNode.h"
	"SubSystems/NodeSystem/CustomNodes/FEEditorTextureSourceNode.cpp"
	"SubSystems/NodeSystem/CustomNodes/FEEditorTextureSourceNode.h"
	"SubSystems/NodeSystem/CustomNodes/FEEditorTextureCreatingNode.cpp"
	"SubSystems/NodeSystem/CustomNodes/FEEditorTextureCreatingNode.h"
)

if(FOCAL_ENGINE_EDITOR_ENABLE_TESTS)
	file(GLOB Tests_SRC
		"Tests/RunAllTests.h"
		"Tests/RunAllTests.cpp"
	)

	file(GLOB Tests_VirtualFileSystem_SRC
		"Tests/VirtualFileSystem/VirtualFileSystemTest.h"
		"Tests/VirtualFileSystem/VirtualFileSystemTest.cpp"
	)

	list(APPEND TEST_SOURCE_FILES
		${Tests_SRC}
		${Tests_VirtualFileSystem_SRC}
	)
endif()

# *************** THIRD_PARTY ***************

file(GLOB textEditor_SRC
	"ThirdParty/textEditor/TextEditor.cpp"
)

link_directories(${GLEW_LIB_DIR})
link_directories(${GLFW_LIB_DIR})

# add the executable
add_executable(FocalEngineEditor WIN32
								 ${EDITOR_SOURCE_FILES}
								 ${FEDearImguiWrapper_SRC}
								 ${FESceneGraphUI_SRC}
								 ${SceneWindow_SRC}
								 ${EditorWindows_SRC}
								 ${Editor_Materials_SRC}
								 ${VisualNodeSystem_CustomNodes_SRC}
								 # *************** SUB_SYSTEM ***************
								 ${ProjectManagement_SRC}
								 ${Network_SRC}
								 ${PluginSystem_SRC}
								 # *************** THIRD_PARTY ***************
								 ${textEditor_SRC}
								 ${TEST_SOURCE_FILES}
)

target_link_libraries(FocalEngineEditor
    PRIVATE
        FEBasicApplication
		VisualNodeSystem
        FocalEngine
		FESceneGraphUI
		FESceneGraphUI_FocalBackend
        ${GLFW_LIBRARY}
        ${GLEW_LIBRARY}
        opengl32.lib
)

if(FOCAL_ENGINE_EDITOR_ENABLE_TESTS)
	target_link_libraries(FocalEngineEditor PRIVATE FocalEngine::GTest)
endif()

target_compile_definitions(FocalEngineEditor PRIVATE SCENE_GRAPH_UI_WITH_FOCAL_ENGINE)

if(CURL_PLUGIN_INSTALLED)
	target_include_directories(FocalEngineEditor PRIVATE "${FE_PLUGINS_DIRECTORY}/CurlPlugin/Public")
endif()

# *************** EDITOR ***************
source_group("Source Files/" FILES ${EDITOR_SOURCE_FILES})
if(USE_STATIC_RUNTIME)
	source_group("Source Files/FocalEngine/e1ff1a0e-000b-5f87-9b08-dcec07635c17" FILES ${Unpacked_NativeScript_e1ff1a0e-000b-5f87-9b08-dcec07635c17_SRC})
endif()
source_group("Source Files/FEDearImguiWrapper" FILES ${FEDearImguiWrapper_SRC})
source_group("Source Files/SubSystems/FESceneGraphUI" FILES ${FESceneGraphUI_SRC})
source_group("Source Files/EditorWindows/SceneWindow" FILES ${SceneWindow_SRC})
source_group("Source Files/EditorWindows" FILES ${EditorWindows_SRC})
source_group("Source Files/Materials" FILES ${Editor_Materials_SRC})
source_group("Source Files/NodeSystem/CustomNodes" FILES ${VisualNodeSystem_CustomNodes_SRC})
# *************** SUB_SYSTEM ***************
source_group("Source Files/ProjectManagement" FILES ${ProjectManagement_SRC})
source_group("Source Files/Network" FILES ${Network_SRC})
source_group("Source Files/PluginSystem" FILES ${PluginSystem_SRC})
# *************** THIRD_PARTY ***************
source_group("Source Files/ThirdParty/textEditor" FILES ${textEditor_SRC})
if(FOCAL_ENGINE_EDITOR_ENABLE_TESTS)
	source_group("Source Files/Tests" FILES ${Tests_SRC})
	source_group("Source Files/Tests/VirtualFileSystemTests" FILES ${Tests_VirtualFileSystem_SRC})
endif()

# set the startup project
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT FocalEngineEditor)

include_directories(
	${CMAKE_CURRENT_SOURCE_DIR}
	${GLEW_INCLUDE_DIR}
	${BASICAPP_THIRDPARTY_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/SubSystems/FocalEngine/SubSystems/FEBasicApplication/ThirdParty/imgui
	${BASICAPP_DIR}
	${FOCAL_ENGINE_INCLUDES}
	${VISUAL_NODE_SYSTEM_DIR}
)

# If building as DLL, copy necessary DLLs to output directory
if(BUILD_SHARED_LIBS)
    add_custom_command(TARGET FocalEngineEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE_DIR:FocalEngine>/glfw3.dll"
            "$<TARGET_FILE_DIR:FocalEngineEditor>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE_DIR:FocalEngine>/FEBasicApplication.dll"
            "$<TARGET_FILE_DIR:FocalEngineEditor>"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE_DIR:VisualNodeSystem>/VisualNodeSystem.dll"
            "$<TARGET_FILE_DIR:FocalEngineEditor>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE_DIR:FocalEngine>/FocalEngine.dll"
            "$<TARGET_FILE_DIR:FocalEngineEditor>"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
			"$<TARGET_FILE_DIR:FESceneGraphUI>/FESceneGraphUI.dll"
			"$<TARGET_FILE_DIR:FocalEngineEditor>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${OpenXRLoader_DLL}
            "$<TARGET_FILE_DIR:FocalEngineEditor>"
    )
endif()

# If using dynamic runtime, copy necessary DLLs to output directory
if(NOT USE_STATIC_RUNTIME)
    add_custom_command(TARGET FocalEngineEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${GLEW_LIB_DIR}/glew32.dll"
            "$<TARGET_FILE_DIR:FocalEngineEditor>"
    )
endif()

fe_add_version_info(FocalEngineEditor FE_EDITOR_ 0.2.0)