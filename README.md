# KickDuck — Kickstart-Inspired Sidechain Volume Shaper (C++ / JUCE VST3)

**KickDuck** は、Nicky Romero / Cableguys の **Kickstart 2** に着想を得た、C++ / JUCE 製のサイドチェイン・ボリュームシェイパー（ダッキング）プラグインです。

## 一番カンタンなビルド方法（GitHub Actions・環境構築不要）

ローカルに Visual Studio や CMake を入れずに、GitHub 上で Windows 用 `.vst3` を自動生成できます。

1. GitHub で新しいリポジトリを作成します（Public / Private どちらでも OK）。
2. このフォルダ内のファイル（`.github` フォルダ、`CMakeLists.txt`、`Source` フォルダなどすべて）をリポジトリにアップロード（または `git push`）します。
   - **注意**: ブラウザからドラッグ＆ドロップでアップロードする場合、隠しフォルダ `.github` が含まれていることを確認してください（もし入らなければ、GitHub 上で「Add file → Create new file」から `.github/workflows/build.yml` を作成して中身を貼り付けても OK です）。
3. リポジトリ上部の **Actions** タブを開くと、`Build KickDuck VST3 (Windows)` が自動で走り始めます（2〜3分で完了）。
4. 完了したワークフローを開き、下部の **Artifacts** から **`KickDuck-Windows-VST3`** をダウンロードして解凍します。
5. 中に入っている **`KickDuck.vst3`** を以下のフォルダにコピーして Ableton Live などの DAW で再スキャンしてください。
   - `C:\Program Files\Common Files\VST3\`
   - ※ 同梱の `KickDuck.exe` を開けば DAW なしでも画面をすぐ確認できます。

## 主な機能

- **8種類のダッキングカーブプリセット**
  - `Nice & Tight` / `Free Form` / `Classic Chain` / `Sub Punch` / `Sharp Drop` / `Deep Pump` / `Soft Duck` / `Gate Step`
  - **Tension** ノブ（または画面上下ドラッグ）でカーブの張り・丸みをリアルタイム変形可能
  - **Phase** ノブ（または画面左右ドラッグ）で位相を -50% ～ +50% シフト可能
- **3種類のトリガーモード**
  - `Sync`: DAWのテンポ・PPQ位置に完全同期（`1/1`, `1/2`, `1/4`, `1/8`, `1/16`）
  - `MIDI`: MIDI Note-On でワンショット発音（変則キックパターン対応）
  - `Audio`: 外部サイドチェイン入力（Sidechain Bus）が `SC THRESH` を超えた瞬間にダッキング開始（50ms クールダウン付き）
- **Band Split（ローエンド限定ダッキング）**
  - 4次 Linkwitz-Riley クロスオーバー（`juce::dsp::LinkwitzRileyFilter`）で低域と中高域を位相ズレなく分割し、指定周波数（30Hz〜1000Hz）以下のみダッキング可能
- **クリックノイズ防止 & リアルタイム・オシロスコープ**
  - 1.5ms のゲインスムージング＋終端フェードでプチノイズを抑制
  - 60 FPS の位相同期オシロスコープで、ダッキング前後の波形・適用カーブ・再生ヘッドをリアルタイム表示

## ローカルでビルドする場合

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```
