#pragma once

#include "SceneWindow/FEAssetViewWindow.h"
#include "CurveAndGradientEditorWidgets.h"

class ParticleEffectEditorWindow : public FEAssetViewWindow
{
	FEUUID ParticleEffectID;
	FEEntity* PreviewEntity = nullptr;
	FEUUID SelectedEmitterID;

	float PlaybackSpeed = 1.0f;
	bool bPaused = false;

	bool bSettingsFolded = false;
	std::unordered_map<std::string, bool> FoldedSections;

	GradientEditorWidget ColorOverLifetimeEditor;
	CurveEditorWidget SizeOverLifetimeEditor;
	float HeightOfOverLifetimeEditorPopup = 0.0f;

	DragAndDropTarget* TextureTarget = nullptr;
	static bool DragAndDropTextureCallback(FEObject* Object, void** Window);
	static FEUUID ParticleEffectIDOfTextureSelection;
	static FEUUID EmitterIDOfTextureSelection;
	static void ChangeTextureCallback(std::vector<FEObject*> SelectionsResult);
	// Returns true if the texture was set.
	static bool SetTextureOfEmitter(const FEUUID& ParticleEffectID, const FEUUID& EmitterID, const FEObject* Texture);

	void RenderPlaybackStrip(ImRect View);
	void RenderEmitters(ImVec2 Min, float MaxHeight);
	void RenderSettings(ImVec2 RightTopCorner, float MaxHeight);
	// Returns true if the section is open.
	bool RenderSectionTitle(const char* Name, float Width);
	// Returns true if a value was changed.
	bool RenderEmitterValues(FEParticleEmitter* Emitter, float Width);
	// Returns true if the popup is open, then ImGui::EndPopup() should be called.
	bool BeginOverLifetimeEditorPopup(const char* ID, const char* Title, float PreviewY);
	// Returns true if a value was changed.
	bool RenderOverLifetimeValues(FEParticleEmitter* Emitter, float FieldsX, float FieldsWidth);
	// Returns true if a value was changed.
	bool RenderRenderingValues(FEParticleEmitter* Emitter, float FieldsX, float FieldsWidth);
	void RemoveSelectedEmitter();

	~ParticleEffectEditorWindow();
public:
	ParticleEffectEditorWindow(FEParticleEffect* ParticleEffect);
	static void Open(FEParticleEffect* ParticleEffect);
	void Render() override;
};