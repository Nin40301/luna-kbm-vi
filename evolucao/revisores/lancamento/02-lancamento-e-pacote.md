# Lançamento, pacote PPSA51258, update/rollback/backup

## 1. APIs de launch — o que é fato, o que é aposta

Fato (fontes primárias em `05-fontes.md`):

- `sceSystemServiceLaunchApp(titleId, argv, param)` existe em libSceSystemService. A
  assinatura (title ID, argv terminado em NULL, parâmetros de launch) segue o
  SharpProspero, cujo `AppLauncher` (usado por Prospero Explorer `PPSA99109` e
  Prospero Multi Tools `PPSA99110`) passa um contexto de launch de **0x20 bytes ou
  null**; checagens de argumento e erros do console são **desconhecidos** (AnyPS5,
  doc de dívida libSceSystemService, commit `4a9b2595…`).
- Há uso real em payload: o sonicloader lança titles instalados com essa chamada a
  partir de um websrv (lê `/system_data/priv/mms/app.db`). Isso prova existência e uso
  em payload, não a semântica exata de retorno/argv no 14.23.
- Leitura do title em execução já é rota conhecida do bridge:
  `sceSystemServiceGetAppIdOfRunningBigApp` + `sceSystemServiceGetAppTitleId`
  (assinaturas como no websrv do ps5-payload-dev). É a forma de **confirmar** um
  launch, em vez de confiar no `rc`.

Apostas do código atual (launch-exp) que o teste precisa validar:

1. `argv = NULL` em vez de array vazio `{NULL}` — a doc diz "null-terminated argv";
   NULL pode ser aceito (contexto null é citado) ou recusado. Não inventar: testar.
2. `param = NULL` em vez de contexto 0x20 zerado — idem.
3. **`rc > 0` = sucesso.** Não provado. Se a convenção for `0 = sucesso` (comum em
   libSce*), o código marca `launch_failed` mesmo com o jogo abrindo — falha
   cosmética, mas confunde o Miguel e o log. Correção futura (fora desta revisão):
   tratar sucesso como "rc registrado + `current_title` vira o title alvo em N s",
   com timeout e fallback manual. Até lá, no teste G6 registrar o `rc` cru.
4. Lançar um "big app" com a página `/test` aberta no navegador do console e o
   launcher já fechado pelo bridge: interação com foco/overlay não provada. O
   fallback manual precisa continuar alcançável se a tela trocar.
5. Símbolo fraco (`weak`) + checagem de NULL: correto e deve ser mantido; build
   seguro nem referencia o símbolo (`KBM_ENABLE_LAUNCH_APP=0`), que é o desenho certo.

Recomendação de desenho (sem alterar código nesta revisão): manter duas builds
separadas e nomeadas como hoje; launch-exp fora da pasta `PPSA51258` (hoje já está —
só ELF solto na entrega), para ninguém trocar o ELF embutido por engano; promover
launch automático a padrão só após G6 com `rc` + confirmação por `current_title`
em pelo menos: 1 title inofensivo + GTA, 2 boots frios.

## 2. Riscos do title ID PPSA51258

- **É o ID do upstream** (PS5-Control-Hub/KBM Bridge, coru182): a busca pública por
  `PPSA51258` só encontra o Hub. Manter = substituir o Hub instalado, herdar
  configurações (`/data/ps5-control-hub/`, migração de `/data/ps5-kbm/`) e o
  comportamento de fechar o launcher. Trocar de ID = app novo, sem migração e com
  dois ícones/bridges disputando USB e porta 8099. **Manter é a escolha certa para
  uso pessoal**, desde que consciente: instalar a LUNA **é** atualizar o Hub.
- **Duplicidade em scan = conflito.** ShadowMountPlus manda evitar duas cópias do
  mesmo title ID na biblioteca escaneada. Backup da pasta antiga **não** pode ficar
  em `/data/homebrew/` (nem USB/ext escaneado) com `sce_sys/param.json` dentro —
  mover para fora dos caminhos de scan ou renomear `sce_sys`. Idem para cópias
  v1/v2/v3 lado a lado no console: no console, **uma** cópia só.
- **Identidade no param.json:** `titleId PPSA51258`, `conceptId 51258`,
  `contentId UP9000-PPSA51258_00-PS5KBMBRIDGE0000`, `contentVersion` subindo por
  entrega (01.001.000 → 01.002.000 → 01.003.000: prática correta, é o número que
  catálogo/console comparam), `masterVersion 01.00`.
  `applicationCategoryType 65536` + `contentBadgeType 2` = área **Mídia**, não
  Jogos — coerente com o README (Z/X troca Mídia/Jogos), mas confirmar que é
  intencional, senão o Miguel procura o ícone no lugar errado.
  `requiredSystemSoftwareVersion`/`sdkVersion` zerados: não bloqueia por fw, também
  não protege — a proteção é o gate G0/G2, não o param.json.
- **Prefixo PPSA em homebrew:** fork do ShadowMountPlus observa que IDs de homebrew
  "confirmado" excluem prefixos CUSA/PPSA/NPXS para certas operações em background.
  Não impede registrar/rodar (o Hub roda assim), mas pode limitar operações
  automáticas do ShadowMountPlus sobre este title. Registrar como limitação
  conhecida, não como defeito da LUNA.
- **ELF duplicado dentro da pasta** (`ps5-control-hub.elf` + `luna-kbm-vi-v3.elf`,
  mesmo hash `090021af…`): o launcher só lê `ps5-control-hub.elf`. A cópia versionada
  ajuda auditoria, mas cria risco de alguém atualizar um e não o outro. Regra de
  update abaixo trata os dois como um arquivo só.
- **Porta 8099 sem senha** (token só nos comandos do teste): LAN confiável, nunca
  port-forward. Já está no README; manter no roteiro de teste.

## 3. Update (quando houver v4+ ou rebuild G0)

Pré-condições: G1 (inventário + backup), bridge parado (F12) ou console recém-bootado
sem bridge, GTA fechado, nada no Autoloader apontando para a LUNA.

1. Enviar a pasta nova para um destino **fora de scan** (ex.: `/data/luna-staging/`)
   e conferir hashes contra o `SHA256SUMS.txt` da entrega.
2. Promover arquivo a arquivo com temporário + rename no mesmo filesystem,
   **`eboot.bin` e `sce_sys/param.json` por último** (padrão do boilerplate
   nativo/ProsperoThemes: update interrompido continua abrindo a versão velha).
   Atualizar `ps5-control-hub.elf` e a cópia versionada juntos; remover cópia
   versionada antiga de dentro da pasta.
3. Subir `contentVersion` a cada entrega (já é a prática) e nunca reusar número com
   conteúdo diferente — inclusive rebuild só de crt (G0) merece bump.
4. Reiniciar o ShadowMountPlus (ou o console) para registrar a troca; conferir
   nome/ícone/versão na biblioteca antes de abrir.
5. Primeiro boot pós-update = teste G3+G4, sem GTA e sem Autoloader.

## 4. Backup (antes do primeiro teste e de cada update)

Copiar para fora do console (PC), com data no nome:

- `/data/homebrew/PPSA51258/` atual (se existir Hub) — guardar fora de scan ao voltar.
- `/data/ps5-control-hub/` e `/data/ps5-kbm/` (configurações; migração é automática
  e de mão única na primeira subida — sem backup não há volta limpa).
- `/data/ghostpad/gc_status.log` (estado anterior, p/ comparar).
- Configuração do Autoloader/Prospero Manager e `/data/shadowmount/config.ini`
  (+ `manual.lst`, se existir).
- Save do GTA (pelo método que o Miguel já usa) antes de qualquer teste com o jogo.
- Anotar: fw, versões de ShadowMountPlus/kstuff/elfldr, title/versão do GTA,
  modelo de teclado/mouse. Sem isso, relato de falha não é reproduzível.

## 5. Rollback

1. F12 para encerrar o bridge; fechar GTA; se travar, botão PS → fechar app; reboot
   só sem escrita em disco em andamento. Não usar rest mode como "reboot".
2. Tirar a LUNA de qualquer Autoloader **antes** do próximo boot.
3. Restaurar a pasta anterior (backup fora de scan → `/data/homebrew/PPSA51258/`,
   `eboot.bin`/`param.json` por último) ou apagar a pasta da LUNA confirmando o
   destino — nunca apagar por padrão de nome parecido.
4. Restaurar `/data/ps5-control-hub/` (+ `/data/ps5-kbm/`) do backup se a config
   tiver sido migrada/alterada; save só do backup pré-teste.
5. Reiniciar ShadowMountPlus/console e confirmar ícone/versão esperados; abrir o
   Hub antigo uma vez para provar a volta antes de declarar rollback concluído.
