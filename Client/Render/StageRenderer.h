//=============================================================================
// StageRenderer.h
// ステージの見た目（クライアントだけ）
//
//  ステージ番号ごとに「背景」と「手前」を描く関数を StageRenderer.cpp の表に登録する。
//  登録されていないステージは、足場の形から自動で描く（形だけ先に作って試せる）。
//=============================================================================
#pragma once
#include "Core/Graphics.h"
#include "Stage/Stage.h"

namespace StageRenderer
{
    void DrawBackground(Graphics& g, int stageId, const Stage& stage, int frame);
    void DrawForeground(Graphics& g, int stageId, const Stage& stage, int frame);
}
