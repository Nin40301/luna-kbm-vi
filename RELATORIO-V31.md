# Relatório v31 — LUNA KBM VI (compatibilidade Fase 0 + inventário de ações)

KBM 0.49.0 · PKG Jogos 01.031.000 · Title PPSA51258.
Base: `app-v30` intacta (hash do PKG conferido antes/depois).
**Não é a v100 e não troca ícone** — `renderer_ready=0`, sombra/ícone
seguem dependendo da coleta E×F no console. A v31 fecha a Fase 0 da
matriz de compatibilidade e expande o inventário action-first, dois
marcos que não dependem da coleta.

## Melhorias reais

### Compatibilidade (matriz Fase 0, `src/kbm_v31.*`)
1. **Matriz completa 3 titles × 5 versões como dados** (15 linhas):
   PPSA38500/PPSA01547/PPSA29660 × 01.002.000–01.003.001, cada combo
   com classe própria (known/compat/refused/unknown). PPSA29660 e
   versões recusadas deixam de cair em `unknown_title` genérico.
2. **Firmware discreto, não faixa.** A faixa v25 0x1400–0x1442 aceitava
   FW inexistente na lista (ex.: 14.30 classificava KNOWN). Agora só
   {14.00, 14.10, 14.20, 14.22, 14.23, 14.40, 14.42}; fora da lista
   recusa. ≤13.60 é stack clássico TF, declarado, nunca compat automático.
3. **KNOWN é o combo exato provado**: PPSA38500 01.002.001 **e** FW
   14.23. Mesmo title/versão em outro FW listado vira compat (só
   coleta), não "known" — a faixa antiga prometia mais que a prova.
4. **Decisão v31 é a autoridade de `write_allowed`** para ícones:
   compat/recusado/desconhecido nunca escrevem, nem com aceite
   experimental e todas as evidências = 1 (o caminho experimental de
   escrita do v25 morreu). Known só escreve com chave de perfil
   completa (instalação/modelo/kstuff/elfldr coletados) + evidências
   + renderer provado; sem renderer é `armed`, sem escrever.
5. **Chave de perfil completa** `fw|title|ver|install|model|kstuff|elfldr`
   com `?` no que falta e `profile_key_complete` — identidade parcial
   nunca parece provada. API `/api/prompt_icons_state` ganha objeto
   `v31` (classe, motivo PT, FW listado/stack, chave, cobertura) e
   `known_profile` corrigido para `fw14.23 exact`.
6. **Coleta enxerga a família inteira**: o snapshot E×F procura
   qualquer title GTA VI (01547/29660 incluídos) só-leitura e grava o
   title real lido do processo (antes: `find_gta()` hardcoded
   PPSA38500 e title gravado fixo). Mais de um processo da família =
   ambíguo, recusa coletar. O hook de mira continua PPSA38500-only,
   byte a byte como antes.

### Inventário de ações (nenhuma tecla faltando, medido)
7. **112 → 161 ações, 16 → 18 contextos.** Novos contextos
   **natação/mergulho** (WASD, Espaço superfície, Q mergulhar, RMB
   strafe) e **paraquedas** (Espaço abrir, F soltar, LMB atirar,
   A/D dirigir). A pé: trocar de personagem, quick navigation, WAiNK,
   inspect, rejeitar ligação. Carro/barco/passageiro/telefone/mapa/
   heli/avião/moto/bicicleta completados (rádio off, baixar/levantar,
   falar, celular, parceiro, buzina/campainha, farol, roda, waypoint,
   voltar ao jogador, navegação WASD no mapa).
8. **Divergências tabela × perfil jogável corrigidas** (o perfil
   `gta6.json` é quem dirige a saída; a tabela action-first divergia):
   bicicleta pedal W=R2 (era Cross), heli/avião yaw A/D=quadrado/círculo
   (era L1/R1), carro farol H=círculo (era D-pad dir.), porta-malas
   U segurar=D-pad esq. segurar (era touchpad segurar).
9. **Cobertura medida na API**: ações/contextos/contextos magros
   (2: minigame e ajustes)/prompts ambíguos (10, recusados sem sinal
   de ação por desenho) + contextos ainda sem prova declarados
   (empurrar/desvirar veículo, minigames individuais, schemes
   Classic/Left-Handed — perfil assume Default).

## Testado na VM
- `tests/test_v31.c` novo: 75 checks — matriz 15 combos × FW
  (conhecido exato, outro FW=compat, 14.30 recusado, 29660 unknown
  nas 5 versões, versão futura recusada), chave completa/parcial,
  decisão (compat nunca escreve nem com tudo=1, known sem chave
  completa só coleta, armed sem renderer, kill OFF), seleção de
  candidato hook/coleta/ambíguo, cobertura. PASS + ASan/UBSan.
- Suíte host completa + HTTP (asserts v31 novos) + i18n: PASS
  (build completo `build_wsl.sh`, log em `entrega/v31/logs/`).
- Coleta v29/v30 intacta: `test_v29`/`test_exf_backend` PASS sem
  alteração de comportamento; só a busca de processo da coleta
  ampliou para a família, read-only.
- Imports do payload idênticos aos da v30 (99, sem calloc/qsort).
- Launcher rebuildado com o ELF novo byte a byte (payload velho
  conferido), staging válido, LunaPkgTool validate/VerifyChecksums
  `Accepted=True`, `IsLaunchReady=True`, roundtrip com payload
  idêntico ao ELF, param 01.031.000.
- PKG 5.195.317 bytes
  `4f69008da11e2ef03a49aa50c8fffa93b1af6ec3b105170f8ff8c6ed460a5226`;
  ELF `f9d02fe3b7874f88e12469399b75768cdb8402b7cd8c54af6e4c737bde9da0d6`.
- v30 intacta (hash do PKG conferido). Nada escrito no PS5.

## Só o PS5 prova
Abertura sem tela preta, classe/motivo v31 na tela/API com o combo
real do Miguel (esperado: known exato, chave incompleta declarada,
`write_allowed=0`), e a coleta E×F igual à v29/v30 (Boot 1 → Boot 2
→ exportar JSON). Ações novas de natação/paraquedas são inventário
declarado até prova jogando. Com candidato sobrevivente, o próximo
marco é sombra validada e o primeiro ícone real triângulo→F atrás do
gate completo — agora com um único dono de `write_allowed`.
