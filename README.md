# Resonanz Comp (VST3 · Windows)

Compressor com modelagem física de célula óptica (painel EL + LDR CdS com memória de luz),
estágio valvulado assimétrico e saturação de transformador, interface verde‑claro "líquida".

## Recursos
- Threshold, Ratio, Attack, Release, Knee, Tube Drive, Makeup, Mix, Ceiling, Output
- Sidechain com filtro passa‑altas de 60 Hz
- Estágio de segurança na saída: **Limiter** (soft) ou **Clipper** (hard) no Ceiling
- Proteção contra NaN/Inf e denormals (ScopedNoDenormals + sanitização por amostra) no processBlock
- Medidores de redução de ganho e de saída, LED de segurança

## Compilar no GitHub (somente Windows)
1. Crie um repositório e envie estes arquivos (branch `main`).
2. A Action **Build Windows VST3** roda automaticamente (ou em Actions → Run workflow).
3. Baixe o artefato `ResonanzComp-Windows-VST3` e copie `Resonanz Comp.vst3` para
   `C:\Program Files\Common Files\VST3`.

## Compilar localmente
Requer Visual Studio 2022 e CMake 3.22+:
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
JUCE é baixado automaticamente (FetchContent). Licença do JUCE: AGPLv3 ou comercial.
