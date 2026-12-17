# Lucent UI para FreeCAD

Mod que troca a aparência da interface do FreeCAD (botões, abas, menus, campos,
barras de rolagem, árvore, painéis) por um visual de "vidro" inspirado no
*Human Interface Guidelines* da Apple. **Só a interface muda.** A vista 3D, os
documentos e o comportamento do FreeCAD ficam como estão.

**Versão 0.1.0, primeira versão pública.** Testada no FreeCAD 1.1.3 no Linux. Windows e
macOS: compilada e testada automaticamente no CI, mas ainda sem teste com o FreeCAD
real (veja [Situação dos testes](#instalar)).

| Claro | Escuro |
|---|---|
| ![](docs/screenshots/freecad11-1-claro.png) | ![](docs/screenshots/freecad11-4-escuro-dialogo.png) |
| ![](docs/screenshots/freecad11-2-claro-dialogo.png) | ![](docs/screenshots/freecad11-6-escuro-part.png) |

Capturas do FreeCAD 1.1.3 com o mod instalado pelo instalador Linux.

## Layout Liquid Glass

| Claro | Escuro, editando um primitivo |
|---|---|
| ![](docs/screenshots/glass-light.png) | ![](docs/screenshots/glass-task-dark.png) |

A vista 3D ocupa a janela inteira e o resto flutua por cima, em vidro fosco. O desfoque
é real: uma cópia desfocada da vista 3D é pintada atrás dos painéis.
- **Barra lateral:** seletor de workbench, árvore do modelo e propriedades (os próprios
  widgets do FreeCAD).
- **Cápsulas no topo:** as barras de ferramentas do workbench ativo, com as mesmas ações.
  Quando não cabem, os últimos botões vão para um menu "›".
- **Botão ☰:** dá acesso a toda a barra de menus, que fica escondida (no macOS continua a
  barra de menus do sistema).
- **Barra de visualização embaixo:** enquadrar, vistas padrão, estilo de desenho.
- **Inspetor à direita:** o painel de tarefas do FreeCAD (diálogos e sugestões) num
  cartão de vidro.
- **Chip de status:** mostra as mensagens da barra de status.

**O que o FreeCAD salva não é alterado.** As barras de ferramentas continuam "visíveis"
para o FreeCAD (só têm tamanho zero), o painel de tarefas fica onde o FreeCAD o coloca,
e a árvore e as propriedades voltam ao painel "Model" antes de o FreeCAD salvar o layout
ao fechar. Testado: depois de uma sessão com o vidro e trocas de workbench, o FreeCAD
sem o mod abre com o layout padrão intacto.

Liga e desliga em Preferências → Lucent UI ("Liquid Glass layout" e "Frosted glass").

Limitações atuais:
- O inspetor usa a largura do painel sobreposto do FreeCAD (cerca de 500 px), e a alça de
  redimensionar desse painel fica escondida.
- No modo vidro não aparecem os controles permanentes da barra de status (estilo de
  navegação, unidades); eles continuam em Preferências.
- As abas de documento ficam escondidas: troque de documento pela árvore ou pelo menu
  Windows.
- A barra de título continua a do sistema (macOS e Windows: próxima fase).
- Testado só no Linux, com renderização por software e sem interação real com o mouse.
  O custo do desfoque numa GPU real ainda não foi medido; dá para desligar.

## Como funciona

O mod **não altera nenhum arquivo da instalação do FreeCAD**. Ele é uma pasta
instalada no diretório de dados do usuário (`<UserAppData>/Mod/LucentUI`) com:

| Parte | O que faz |
|---|---|
| `style/` (C++/Qt6) | Plugin de estilo Qt (`QStyle`), chamado `Lucent`. Desenha todos os controles: materiais de vidro, cápsulas, cores semânticas, animações. Usa o estilo Fusion do Qt como base para o que não desenha. |
| `addon/LucentUI/lucent_ui.py` | Carregador. Registra o caminho do plugin no Qt, faz o FreeCAD usar o estilo (parâmetro `MainWindow/QtStyle`) e desliga o stylesheet do tema enquanto o mod está ativo. **Ao sair, devolve os parâmetros originais do usuário.** |
| `addon/LucentUI/icons/` + `lucent_icons.py` | Tema de ícones duotone (veja "Ícones"). |
| `addon/LucentUI/lucent_shell.py` | Layout Liquid Glass (veja acima). |
| `addon/LucentUI/overlay.qss` | Deixa transparentes os painéis que o FreeCAD sobrepõe à vista 3D. |
| `addon/LucentUI/fonts/` | Fonte Inter (licença OFL), usada no Windows e no Linux. No macOS fica a fonte do sistema. |

No tema escuro, o fundo da vista 3D passa a ser um gradiente cinza-escuro (de `#343436`
a `#222224`). O fundo escolhido pelo usuário volta ao trocar para o claro, ao desativar
o mod ou ao fechar o FreeCAD. Se o usuário mudar o fundo nas preferências enquanto o
escuro está ativo, a escolha dele é mantida.

Se o plugin não puder ser carregado (Qt incompatível, binário ausente), o FreeCAD
abre normalmente com o tema de sempre.

### Compatibilidade binária

O plugin deve ser compilado com a **versão mais antiga de Qt 6** que se quer
suportar: um plugin Qt carrega em versões iguais ou mais novas do Qt 6, nunca
mais antigas. Testado: compilado com Qt **6.4.2** e carregado no FreeCAD
**26.3** (conda-forge, Qt **6.11.3**) no Linux. Windows e macOS ainda **não foram
testados**.

## Instalar

Baixe o instalador do seu sistema em
[Releases](https://github.com/Marcosvgds/FreeCad_MOD/releases). Um instalador por sistema, sem precisar de administrador. Ele copia o mod para a pasta
`Mod` de cada diretório de dados do FreeCAD encontrado, inclusive os por versão
(`v1-1`, `v26-3`…). Abra o FreeCAD pelo menos uma vez antes de instalar, para esses
diretórios existirem.

| Sistema | Arquivo | Desinstalar |
|---|---|---|
| Windows | `LucentUI-<versão>-windows-setup.exe` (NSIS; em `%APPDATA%\FreeCAD`) | "Aplicativos instalados" do Windows, ou `%APPDATA%\FreeCAD\LucentUI-uninstall.exe` |
| macOS | `LucentUI-<versão>-macos.pkg` (em `~/Library/Application Support/FreeCAD`) | No Terminal: `rm -rf ~/Library/Application\ Support/FreeCAD/Mod/LucentUI ~/Library/Application\ Support/FreeCAD/v*/Mod/LucentUI` |
| Linux | `LucentUI-<versão>-linux-x86_64.run` (também Flatpak, Snap e `~/.FreeCAD`) | `sh LucentUI-…run -- --uninstall` |

Depois de instalar, abra o FreeCAD. Ao desinstalar, o tema do FreeCAD volta na próxima
abertura. Os instaladores não são assinados: o SmartScreen (Windows) e o Gatekeeper
(macOS) avisam na primeira execução; o [roteiro de teste](docs/TESTING.md) explica como
liberar.

Situação dos testes:
- **Linux, FreeCAD 1.1.3** (conda-forge, Qt 6.11): instalador `.run` testado de ponta a
  ponta (instalação, estilo, layout, ícones, diálogos, temas claro e escuro, restauração
  das configurações ao fechar). Também testado numa versão de desenvolvimento (26.3).
- **Windows e macOS**: o plugin é compilado e carregado por um teste automático no CI
  (Windows x64, macOS Intel e Apple Silicon), e os instaladores são gerados, mas
  **ainda não foram executados com o FreeCAD real**.
- **FreeCAD 1.0**: não testado.

Os instaladores são gerados por `installer/build_installers.sh` a partir do addon montado.

## Compilação automática (GitHub Actions)

`.github/workflows/build.yml` compila o plugin para Linux x86_64, Windows x64 e macOS
(Intel e Apple Silicon) contra o Qt **6.5.3** do conda-forge, o mesmo Qt dos pacotes
oficiais do FreeCAD. Por compatibilidade binária, o plugin carrega em FreeCAD com
Qt 6.5 ou mais novo. Em cada plataforma, um teste de fumaça carrega o plugin pelo
`QStyleFactory` e renderiza a galeria. Depois, o workflow monta o addon com todos os
plugins (`LucentUI-addon`) e os três instaladores, todos disponíveis como artefatos.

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

Em **Editar → Preferências → Lucent UI**:

![](docs/screenshots/preferences-light.png)

Ou no console Python do FreeCAD:

```python
import lucent_ui
lucent_ui.set_appearance("dark")    # "auto" (segue o sistema), "light", "dark"
lucent_ui.set_accent("#FF9500")     # cor de destaque; "system" = cor do sistema; "" = azul
lucent_ui.set_dark_view(False)      # no tema escuro, manter o seu fundo da vista 3D
lucent_ui.disable()                 # desliga (vale também para as próximas aberturas)
lucent_ui.enable()
```

Ficam guardadas em `User parameter:BaseApp/Preferences/Mod/LucentUI`
(`Enabled`, `Appearance`, `Accent`, `UseFont`, `Icons`, `DarkView`, `GlassLayout`, `Blur`). As variáveis de ambiente
`LUCENT_APPEARANCE`, `LUCENT_ACCENT`, `LUCENT_NO_ANIMATIONS=1` e
`LUCENT_TRANSLUCENT_POPUPS=0|1` têm prioridade.

## Situação e próximos passos

- [x] Fase 1: plugin de estilo (botões, abas segmentadas, menus, campos, combos,
      spin boxes, checkboxes, sliders, barras de rolagem, árvore, cabeçalhos,
      group boxes, progresso, tooltips), claro e escuro, animações de hover e
      clique, troca de tema ao vivo.
- [x] Ícones duotone: núcleo, PartDesign, Part e Sketcher (veja abaixo).
- [ ] Ícones dos demais workbenches; ajustes manuais de ícones convertidos.
- [x] Layout Liquid Glass (vista 3D em tela cheia, painéis e ferramentas flutuantes).
- [ ] Barra de título nativa por sistema: macOS (barra transparente e vidro do
      sistema), Windows 11 (Mica/Acrylic e cantos arredondados do DWM), Linux
      (blur no KDE e alternativa sólida nos demais).
- [ ] Menus com cantos arredondados e transparência no Windows (hoje usam máscara,
      com borda serrilhada). No X11 também usam máscara.
- [x] Página de preferências dentro do FreeCAD.
- [x] Instaladores: `.exe` (Windows), `.pkg` (macOS), `.run` (Linux), gerados no CI.
- [x] Teste completo no Linux com FreeCAD 1.1.3.
- [ ] Testes em Windows e macOS com o FreeCAD real.
- [ ] Ícones consistentes ao trocar claro/escuro com o FreeCAD aberto (hoje alguns
      ícones só se acertam depois de reabrir).

### Ícones

![](docs/screenshots/icons-light.png)
![](docs/screenshots/icons-dark.png)

Estilo **duotone**: contorno na cor do texto e preenchimento translúcido. A cor de
destaque marca o que a ferramenta cria (no FreeCAD, o amarelo). Vermelho e verde
seguem o vermelho e o verde do sistema Apple. Os sólidos existentes recebem um
preenchimento neutro. Na primeira versão foram convertidos **708 ícones**: núcleo
(Gui), PartDesign, Part e Sketcher.

| Origem | Quantidade | Como |
|---|---|---|
| Ícones do próprio FreeCAD | 635 | `tools/icons/duotone.py` mantém a geometria original e troca a pintura: achata gradientes, remove brilhos e sombras, padroniza os traços e mapeia as cores para a paleta (inclusive "linha normal" → cor do texto e "linha de construção" → destaque, no Sketcher). |
| Comandos genéricos (abrir, salvar, desfazer, copiar…) | 73 | Ícones Phosphor duotone (MIT), mapeados em `tools/icons/generic_map.json`. |

Os ícones são **modelos** com cores-sentinela. Ao abrir, o carregador gera uma cópia
colorida para a aparência e a cor de destaque atuais (`addon/LucentUI/.cache/`) e
aponta para ela o tema de ícones externo do FreeCAD
(`Preferences/Bitmaps/ExternalTheme`), sem alterar a instalação. Apagar a pasta do
mod desliga o tema, porque o FreeCAD ignora um caminho que não existe.

Limitações:
- O FreeCAD lê o tema de ícones ao abrir. **Na primeira ativação é preciso reiniciar
  o FreeCAD.**
- Ao trocar claro/escuro ou a cor de destaque com o FreeCAD aberto, os ícones das
  barras de ferramentas e dos menus mudam na hora. Os da árvore, do seletor de
  workbench e dos painéis só mudam ao reiniciar.
- A conversão é automática. Alguns ícones ainda pedem ajuste manual (por exemplo
  linhas "tubo" duplas em parte das variantes de construção do Sketcher).
- Os demais workbenches (TechDraw, BIM, CAM, Draft, FEM, Assembly…) ainda usam os
  ícones originais.

Para regenerar os modelos (precisa de `lxml` e do pacote npm `@phosphor-icons/core`):

```bash
python3 tools/icons/build_icons.py --freecad-src ../FreeCAD/src --phosphor node_modules/@phosphor-icons/core/assets/duotone
```

Para desligar só os ícones, no console Python do FreeCAD:

```python
lucent_ui.set_icons(False)
```

## Licenças

- Código: LGPL-2.1-or-later (arquivo `LICENSE`).
- Fonte Inter: SIL Open Font License 1.1 (`addon/LucentUI/fonts/OFL.txt`).
- Ícones derivados dos ícones do FreeCAD: LGPL-2.1-or-later, autores do FreeCAD
  (os autores constam nos metadados dos arquivos originais).
- Ícones Phosphor: MIT (`addon/LucentUI/icons/LICENSE-Phosphor.txt`).
- Nenhum recurso da Apple (SF Pro, SF Symbols, imagens) é incluído. "Apple" e os
  nomes de produtos da Apple são marcas da Apple Inc.; este projeto não tem
  relação com a Apple.
