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
	bool bEmissionStoppedByUser = false;
	float SecondsAfterFinish = 0.0f;

	bool bSettingsFolded = false;
	std::unordered_map<std::string, bool> FoldedSections;

	GradientEditorWidget ColorOverLifetimeEditor;
	CurveEditorWidget SizeOverLifetimeEditor;
	float HeightOfOverLifetimeEditorPopup = 0.0f;

	bool bTimelineFolded = false;
	std::unordered_set<FEUUID> FoldedTimelineLanes;
	std::unordered_set<FEUUID> HiddenTimelineLanes;
	double FirstSecondOfTimeline = 0.0;

	int SelectedBurstIndex = 0;
	int DraggedBurstIndex = -1;
	double CycleStartOfDraggedBurst = 0.0;

	DragAndDropTarget* TextureTarget = nullptr;
	static bool DragAndDropTextureCallback(FEObject* Object, void** Window);
	static FEUUID ParticleEffectIDOfTextureSelection;
	static FEUUID EmitterIDOfTextureSelection;
	static void ChangeTextureCallback(std::vector<FEObject*> SelectionsResult);
	// Returns true if the texture was set.
	static bool SetTextureOfEmitter(const FEUUID& ParticleEffectID, const FEUUID& EmitterID, const FEObject* Texture);

	// Effect without looping emitters is played again after it has finished.
	void ReplayFinishedEffect();
	float GetPlaybackStripHeight(float ViewHeight) const;
	void RenderPlaybackStrip(ImRect View, float StripHeight);
	// Lanes of emitters over the time of the effect, with a time axis and chips of hidden lanes.
	void RenderTimeline(ImVec2 Min, ImVec2 Max);
	// Start delay, cycles and bursts of the emitter. Returns true if a burst was changed.
	bool RenderTimelineLane(FEParticleEmitter* Emitter, ImVec2 Min, ImVec2 Size, bool bFolded);
	void RenderEmitters(ImVec2 Min, float MaxHeight);
	void RenderSettings(ImVec2 RightTopCorner, float MaxHeight);
	// Returns true if the section is open.
	bool RenderSectionTitle(const char* Name, float Width);
	// Returns true if a value was changed.
	bool RenderEmitterValues(FEParticleEmitter* Emitter, float Width);
	// Returns true if a value was changed.
	bool RenderSelectedBurst(FEParticleEmitter* Emitter, float FieldsX, float FieldsWidth);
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