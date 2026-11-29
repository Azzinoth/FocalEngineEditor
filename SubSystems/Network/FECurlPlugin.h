#pragma once

#include "../FocalEngine/FEngine.h"
using namespace FocalEngine;

// Public folder of CurlPlugin is in include directories only when plugin was installed by CMake.
#if __has_include("CurlPluginInterface.h")
	#include "CurlPluginInterface.h"
	#define FE_CURL_PLUGIN_INTERFACE_AVAILABLE
#else
	class CurlPluginInterface;
#endif

// nullptr if CurlPlugin is not loaded or has other version of its interface.
inline CurlPluginInterface* GetCurlPlugin()
{
#ifdef FE_CURL_PLUGIN_INTERFACE_AVAILABLE
	CurlPluginInterface* Plugin = PLUGIN_MANAGER.GetPlugin<CurlPluginInterface>(UNIQUE_ID.FromString(CurlPluginInterface::PluginID));
	if (Plugin == nullptr || Plugin->GetInterfaceVersion() != CurlPluginInterface::InterfaceVersion)
		return nullptr;

	return Plugin;
#else
	return nullptr;
#endif
}