# Lucent UI para FreeCAD

Mod que troca a aparência da interface do FreeCAD (botões, abas, menus, campos,
barras de rolagem, árvore, painéis) por um visual de "vidro" inspirado no
*Human Interface Guidelines* da Apple. **Só a interface muda.** A vista 3D, os
documentos e o comportamento do FreeCAD ficam como estão.

| Claro | Escuro |
|---|---|
| ![](docs/screenshots/freecad-light.png) | ![](docs/screenshots/freecad-dark.png) |
| ![](docs/screenshots/gallery-light.png) | ![](docs/screenshots/gallery-dark.png) |

## Como funciona

O mod **não altera nenhum arquivo da instalação do FreeCAD**. Ele é uma pasta
instalada no diretório de dados do usuário (`<UserAppData>/Mod/LucentUI`) com:

| Parte | O que faz |
|---|---|
| `style/` (C++/Qt6) | Plugin de estilo Qt (`QStyle`), chamado `Lucent`. Desenha todos os controles: materiais de vidro, cápsulas, cores semânticas, animações. Usa o estilo Fusion do Qt como base para o que não desenha. |
| `addon/LucentUI/lucent_ui.py` | Carregador. Registra o caminho do plugin no Qt, faz o FreeCAD usar o estilo (parâmetro `MainWindow/QtStyle`) e desliga o stylesheet do tema enquanto o mod está ativo. **Ao sair, devolve os parâmetros originais do usuário.** |
| `addon/LucentUI/fonts/` | Fonte Inter (licença OFL), usada no Windows e no Linux. No macOS fica a fonte do sistema. |

Se o plugin não puder ser carregado (Qt incompatível, binário ausente), o FreeCAD
abre normalmente com o tema de sempre.

### Compatibilidade binária

O plugin deve ser compilado com a **versão mais antiga de Qt 6** que se quer
suportar: um plugin Qt carrega em versões iguais ou mais novas do Qt 6, nunca
mais antigas. Testado: compilado com Qt **6.4.2** e carregado no FreeCAD
**26.3** (conda-forge, Qt **6.11.3**) no Linux. Windows e macOS ainda **não foram
testados**.

## Compilar

Requisitos: CMake ≥ 3.21, compilador C++17, Qt 6 (Core, Gui, Widgets) ≥ 6.4.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build
```

```bash
python3 tools/stage_addon.py --build build --out dist
```

O resultado fica em `dist/LucentUI/`. Copie essa pasta para a pasta `Mod` do
diretório de dados do usuário do FreeCAD. Para descobrir o diretório, rode no
console Python do FreeCAD:

```python
FreeCAD.getUserAppDataDir()
```

### Galeria de testes (sem FreeCAD)

```bash
./build/tools/gallery/lucent_gallery --appearance dark
```

Opções: `--appearance light|dark`, `--factory` (carrega pelo plugin, com
`QT_PLUGIN_PATH=build/plugins`), `--menu`, `--shot arquivo.png`, `--style Fusion`
(para comparar).

## Configurações

No console Python do FreeCAD:

```python
import lucent_ui
lucent_ui.set_appearance("dark")    # "auto" (segue o sistema), "light", "dark"
lucent_ui.set_accent("#FF9500")     # cor de destaque; "system" = cor do sistema; "" = azul
lucent_ui.disable()                 # desliga (vale também para as próximas aberturas)
lucent_ui.enable()
```

Ficam guardadas em `User parameter:BaseApp/Preferences/Mod/LucentUI`
(`Enabled`, `Appearance`, `Accent`, `UseFont`). As variáveis de ambiente
`LUCENT_APPEARANCE`, `LUCENT_ACCENT`, `LUCENT_NO_ANIMATIONS=1` e
`LUCENT_TRANSLUCENT_POPUPS=0|1` têm prioridade.

## Situação e próximos passos

- [x] Fase 1: plugin de estilo (botões, abas segmentadas, menus, campos, combos,
      spin boxes, checkboxes, sliders, barras de rolagem, árvore, cabeçalhos,
      group boxes, progresso, tooltips), claro e escuro, animações de hover e
      clique, troca de tema ao vivo.
- [ ] Ícones (veja abaixo).
- [ ] Barra de título nativa por sistema: macOS (barra transparente e vidro do
      sistema), Windows 11 (Mica/Acrylic e cantos arredondados do DWM), Linux
      (blur no KDE e alternativa sólida nos demais).
- [ ] Menus com cantos arredondados e transparência no Windows (hoje usam máscara,
      com borda serrilhada). No X11 também usam máscara.
- [ ] Página de preferências dentro do FreeCAD.
- [ ] Instaladores: `.exe` (Windows), `.pkg` (macOS), script/AppImage helper (Linux).
- [ ] Testes em Windows e macOS.

### Ícones

O FreeCAD procura ícones por nome numa pasta externa
(`Preferences/Bitmaps/ExternalTheme`: `Enabled`, `Path`, `PreferExternal`).
Basta um SVG com o mesmo nome do original (`Std_New.svg`, `PartDesign_Pad.svg`
etc.), sem alterar a instalação. São cerca de 1.700 ícones no total (Gui ≈ 280,
Sketcher ≈ 290, TechDraw ≈ 190, BIM ≈ 170 …), então o trabalho precisa ser feito
por etapas.

## Licenças

- Código: LGPL-2.1-or-later (arquivo `LICENSE`).
- Fonte Inter: SIL Open Font License 1.1 (`addon/LucentUI/fonts/OFL.txt`).
- Nenhum recurso da Apple (SF Pro, SF Symbols, imagens) é incluído. "Apple" e os
  nomes de produtos da Apple são marcas da Apple Inc.; este projeto não tem
  relação com a Apple.
