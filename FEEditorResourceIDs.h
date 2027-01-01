#pragma once

#include "../FEngine.h"

namespace FocalEngine
{
	namespace FEEditorResourceIDs
	{
		// Shaders.
		inline constexpr FEUUID HaloDrawObjectShader = FEUUID::from_string("6a1a8451-1406-5cce-b5bf-935a2d4c2cab").value();
		inline constexpr FEUUID HaloDrawInstancedObjectShader = FEUUID::from_string("46d24d6e-fe42-578a-bbc3-a008f717f21a").value();
		inline constexpr FEUUID HaloFinalShader = FEUUID::from_string("5f8bac6a-5786-5e59-b789-0e5334ea0623").value();
		inline constexpr FEUUID MeshPreviewShader = FEUUID::from_string("1689e70b-fb91-5dcb-8f4a-706283efab65").value();
		inline constexpr FEUUID MeshViewShader = FEUUID::from_string("cd6e7ef2-fbf7-5396-a5b8-4c483e96c70e").value();
		inline constexpr FEUUID PixelAccurateSelectionShader = FEUUID::from_string("7e6a723b-40a1-511a-9bb7-3b9ea88d50b6").value();
		inline constexpr FEUUID PixelAccurateInstancedSelectionShader = FEUUID::from_string("a009f2e9-39a0-5582-ba05-b79b55865210").value();
		inline constexpr FEUUID EditorGridShader = FEUUID::from_string("a8e041bb-d681-54a5-912d-84cb889feba0").value();
		inline constexpr FEUUID SceneIconShader = FEUUID::from_string("422400c9-d2e1-5a26-b571-1722e5829e40").value();
		inline constexpr FEUUID CubeTextureViewShader = FEUUID::from_string("9fe10a8b-a6a8-5c44-80d2-361e1b64da1d").value();
		inline constexpr FEUUID ShadowMapViewShader = FEUUID::from_string("2be6dd83-b28a-4737-ae04-c5be81d188ae").value();
		inline constexpr FEUUID ShadowMapSceneColorsShader = FEUUID::from_string("b38745fb-7f18-41a5-a708-5ea1ccdc24f3").value();
	}
}
