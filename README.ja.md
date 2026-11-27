# ItemPhysicLite (LeviLamina Client)

[English README (README.md)](README.md)

**Minecraft: Bedrock Edition 1.26.60.5 / LeviLamina Client (26.60.x)** 向けの軽量なネイティブ C++20 クライアント Mod です。[**CreativeMD/ItemPhysicLite**](https://github.com/CreativeMD/ItemPhysicLite) を参考に、ドロップアイテムの上下浮遊アニメーションを「空中での自然な回転」と「地面での平置き」に置き換えます。

---

## 対応環境

- **Minecraft: Bedrock Edition**: `1.26.60.5` (Windows x64 / GDK)
- **LeviLamina Client**: `26.60.9`（26.60.x クライアントランタイム）
- **マルチプレイ対応**: 100% クライアントサイドの描画 Mod です。拾得範囲・当たり判定・消滅時間などの挙動はバニラと完全に同一です。

---

## 主な特徴

- **自然な空中回転**: ドロップされたアイテムが幾何学的中心（重心）を軸に空中で滑らかに回転します。投げたアイテムは進行方向に合わせて前転し、水中では減速します。
- **滑らかな着地・静止**: 着地時に一瞬で角度や高さがワープせず、最も近い平らな面へ自然に倒れ込んで静止します。
  - **立方体 3D ブロック**: 最も近い 90° 面で平らに静止。
  - **非立方体 3D ブロック**（階段・ハーフブロック・フェンス・チェスト・頭など）: 底面を下にして安定着地。
  - **薄い 2D アイテム**（ツール・食料・素材、および花・松明・レール・はしご等の 2D 表示ブロック）: 表または裏で地面にペタッと平置き。
- **めり込み・チラつき防止**: 現在の傾きに応じて底面の高さを連続計算するため角が地面にめり込まず、重なったアイテム同士の Z-fighting も微小なオフセットで軽減します。
- **UI・額縁・ポーズ対応**: インベントリ・HUD・額縁・地図描画には影響せず、ゲーム一時停止中は回転も停止します。

---

## 導入方法

### Lip（LeviMC）から導入
```bash
lip install github.com/sh-ayu/ItemPhysicLite
```

### 手動導入
1. Minecraft Bedrock `1.26.60.5` 用の **LeviLamina Client**（`26.60.x`）を導入します（LeviLauncher 等）。
2. GitHub Releases から `ItemPhysicLite-client-windows-x64.zip` をダウンロードします。
3. Minecraft を終了し、ZIP 内の `ItemPhysicLite` フォルダをインスタンスの `mods/` 配下へ展開します：
   ```text
   <インスタンス>/mods/ItemPhysicLite/
     ├── ItemPhysicLite.dll
     ├── manifest.json
     └── LICENSE
   ```
4. Minecraft を起動します。

---

## ソースからのビルド

### 必要環境
- Windows x64、[xmake](https://xmake.io/) 3.0+、LLVM `clang-cl`、Visual Studio Build Tools (MSVC)
- `levilamina` xmake パッケージ（`--ll_sdk=package`）、またはローカル LeviLamina ヘッダ（`--ll_src=<パス>`）＋ `sdk/LeviLamina.lib`（`--ll_sdk=fallback`、既定）

### ビルド手順
```powershell
xmake f -p windows -a x64 -m release --ll_sdk=fallback -y
xmake build ItemPhysicLite
```

ビルド成果物は `bin/ItemPhysicLite/` に出力されます。

---

## クレジット＆ライセンス

- **参考 Mod**: [CreativeMD/ItemPhysicLite](https://github.com/CreativeMD/ItemPhysicLite)（Java Edition）
- **ライセンス**: **MIT License** の下で公開されます。詳細は [LICENSE](LICENSE) をご覧ください。
