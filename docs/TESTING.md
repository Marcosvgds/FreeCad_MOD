# Roteiro de teste no Windows e no macOS

Tempo estimado: 20 a 30 minutos por sistema.

## 1. Obter o mod

**Opção A, instaladores prontos (recomendada).**
Abra https://github.com/Marcosvgds/FreeCad_MOD/actions, entre na execução mais recente
do workflow **build** com sinal verde e baixe, em "Artifacts":
- `installers-linux-windows`: contém `LucentUI-<versão>-windows-setup.exe`;
- `installer-macos`: contém `LucentUI-<versão>-macos.pkg`.

**Opção B, compilar no próprio computador.**
- Windows: instale o "Visual Studio 2022 Build Tools" com a carga "Desenvolvimento para
  desktop com C++". Depois, na pasta do repositório:
  ```
  powershell -ExecutionPolicy Bypass -File tools\build_windows.ps1
  ```
- macOS: rode `xcode-select --install` uma vez. Depois, na pasta do repositório:
  ```
  sh tools/build_local.sh
  ```
Os scripts baixam o Qt certo (conda-forge 6.5.3) para `.lucent-build/`, compilam, fazem
um teste rápido do plugin e instalam o mod.

## 2. Instalar
1. Abra o FreeCAD uma vez e feche, para ele criar a pasta de configurações.
2. Rode o instalador (`.exe` ou `.pkg`), ou o script da opção B.
   - No macOS, um `.pkg` sem assinatura pode ser bloqueado: clique com o botão direito →
     Abrir, ou libere em Ajustes do Sistema → Privacidade e Segurança.
   - No Windows, o SmartScreen pode avisar sobre editor desconhecido: "Mais informações"
     → "Executar assim mesmo".
3. Abra o FreeCAD. Feche e abra de novo: os ícones novos aparecem a partir da segunda abertura.

## 3. O que conferir

Marque ✔/✘ e anote o que estranhar:

**Visual**
- [ ] Botões, abas, menus e campos com o visual novo (cantos arredondados, azul de destaque).
- [ ] Layout Liquid Glass: vista 3D na janela inteira, barra lateral à esquerda, cápsulas no
      topo, barra de visualização embaixo.
- [ ] O vidro da barra lateral deixa ver o modelo desfocado por trás.
- [ ] Preferências → Lucent UI → Aparência "Dark": tudo escurece, incluindo o fundo 3D.
- [ ] Ícones novos nas barras de ferramentas e na árvore (depois de reabrir).

**Funcionamento**
- [ ] Botão ☰ abre todos os menus (no macOS a barra de menus do sistema continua).
- [ ] Criar um Body e um Pad: o diálogo aparece no cartão de vidro à direita e OK/Cancelar
      funcionam.
- [ ] Editar um Sketch e sair do Sketch.
- [ ] Trocar de workbench (Part, Sketcher, TechDraw): as cápsulas mudam.
- [ ] Girar e dar zoom no modelo: o desfoque acompanha sem travar. Anote se ficar lento.
- [ ] Redimensionar e maximizar a janela: os painéis se reposicionam.

**Segurança**
- [ ] Preferências → Lucent UI → desmarcar "Use the Lucent interface" → OK: o FreeCAD volta
      ao normal.
- [ ] Com o FreeCAD fechado, desinstalar e abrir o FreeCAD: layout padrão, com barras de
      ferramentas, menus e painéis.
      - Windows: Configurações → Aplicativos instalados → "Lucent UI for FreeCAD" → Desinstalar.
      - macOS (no Terminal):
        ```
        rm -rf ~/Library/Application\ Support/FreeCAD/Mod/LucentUI ~/Library/Application\ Support/FreeCAD/v*/Mod/LucentUI
        ```

## 4. Como me mandar o resultado
1. Preferências → Lucent UI → **Copy diagnostics** (ou, no console Python do FreeCAD,
   `import lucent_ui; lucent_ui.diagnose()`). O relatório vai para a área de transferência.
2. Cole o relatório aqui, com capturas de tela e a lista de ✔/✘.
3. Se algo falhar ao abrir: Exibir → Painéis → **Report view** e copie as linhas com "Lucent".
