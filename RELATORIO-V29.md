# Relatório v29 — LUNA KBM VI (candidato que sobrevive ao reboot)

KBM 0.47.0 · PKG Jogos 01.029.000 · Title PPSA51258.
Base: `app-v28` intacta (hashes conferidos antes/depois).
**Não é a v100 e não troca ícone** — `renderer_ready=0`. A v29 fecha
as contradições que a auditoria apontou na coleta: mesmo com
persistência (v28), um candidato real ainda não sobreviveria ao
boot 2 nem à retenção de evidência.

## Melhorias reais

1. **Candidato por offset, não endereço absoluto.** A chave do
   diferencial é `addr - base` para páginas dentro da janela da
   imagem, então o mesmo campo sobrevive ao ASLR entre boots.
   Página de heap mantém endereço absoluto com `key_is_offset=0`
   declarado. Descoberta pela **união E∪F** (antes: só a primeira
   captura E). Export ganha `candidates_dropped` e `schema_version:2`.
2. **Retenção que preserva os dois boots.** Evicção (4 capturas/cena)
   nunca apaga a única captura de um boot enquanto outro boot tem
   duplicata na cena — a evidência do boot 1 não some no boot 2.
3. **Parcial `time_cap` não é descartado nem rotulado.** Scan que
   estoura 30 s guarda as páginas como evidência parcial, mas nunca
   conta rótulo nem entra no diferencial.
4. **Janela rotativa do scanner.** Cada rotação completa do wizard
   escaneia a próxima janela de 64 MiB da memória legível (cenas da
   mesma rotação compartilham a janela); página do prompt além da
   primeira janela deixa de ser ponto cego determinístico. Se tudo
   legível cabe numa janela, nada é pulado.
5. **Cobertura negativa por cena.** Contadores N/V/M separados;
   cobertura só fecha com N≥3 **e** M≥2 (antes dava para fechar sem
   nenhuma prova de ausência em menu). Persistência formato 2
   (blob v1 da v28 ainda é aceito na leitura).
6. **Trava ao concluir.** Coleta completa recusa novas capturas
   (`collection_complete`) até exportar/resetar — clicar a mais não
   evicta evidência provada.

## Testado na VM
- `tests/test_v29.c` novo: 46 checks — candidato por offset
  sobrevivendo a bases diferentes entre boots, evicção preservando
  os dois boots, parcial sem rótulo, cobertura sem M não fecha,
  trava ao concluir, persistência formato 2. PASS + ASan/UBSan.
- Suíte host completa, HTTP, i18n: PASS. Dois testes antigos
  pegaram regressões reais no caminho (chave absoluta abaixo da
  base; janela rotativa em memória pequena) e foram corrigidos no
  código, não no teste.
- Build PS5 completo, launcher com ELF novo byte a byte, staging
  válido, LunaPkgTool validate/VerifyChecksums `Accepted=True`,
  roundtrip idêntico, param 01.029.000.
- Imports do payload idênticos aos da v28/v27 (99, sem calloc/qsort).
- PKG 5.195.317 bytes
  `b4ea5c516da8b85d7ca507b0ee69229eb9e712c9630175b0c15314752c098062`;
  ELF `267dbf8cb7cf864bfbcbf9ef68cb047870b9ee04aad466bc7bb15804765befe5`.
- v28 intacta. Nada escrito no PS5 pelo agente.

## Só o PS5 prova
Coleta completa nos 2 boots com a v29 (roteiro igual ao da v28) e
export do JSON. Com candidato sobrevivente por offset, a próxima
etapa valida a sombra contra os rótulos e prepara o primeiro ícone
real (triângulo→F) atrás do gate completo. Sem candidato, o
resultado honesto é declarado e o plano muda.
