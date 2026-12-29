# LUNA KBM VI — matriz de compatibilidade kstuff / firmware / loader

Pesquisa em fontes primárias (repositórios, releases, README e issues oficiais) em 2026-12-28. Nada foi escrito no PS5 e nenhum binário de terceiros foi baixado/executado neste ciclo. “Comprovado” aqui significa comprovado pelo autor/testador citado na fonte primária, não pela LUNA no console do Miguel. A prova da LUNA continua sendo o teste real no PS5 14.23 dele.

## Veredito curto

O PKG da LUNA **não é agnóstico de qualquer stack**. Ele depende do contrato **kstuff FPKG/FSELF fake-signed**: programas fake-signed, imagem não cifrada marcada como fake-signed e licença de teste/debug. Dentro dessa família ele é, em tese, **agnóstico da variante**: ElKerninoStuff 14.xx e kstuff-ng v1.06 `kstuff-14xx.elf` implementam o mesmo contrato e nenhum dos dois deveria exigir um PKG diferente. Isso ainda é **declarado/pendente para a LUNA**, não comprovado, até o teste real em cada variante.

Consequências práticas:

- Sem kstuff, com kstuff desativado, com arquivo errado para o firmware ou com HEN sem FPKG/FSELF, o PKG pode até instalar, mas não deve abrir.
- Um kstuff por boot. Nunca empilhar ElKerninoStuff + kstuff-ng + outro kstuff.
- Só instalar/abrir a LUNA depois da mensagem de prontidão **`FPKG patch installed successfully`**. A notificação de boas-vindas/welcome aparece antes e **não** é o sinal.
- Se aparecer **`FPKG patch installation failed. FPKG is disabled.`**, não é a LUNA: o patch FPKG não ficou pronto. Guardar foto/logs e reiniciar limpo.
- Depois que o app abre, a LUNA ainda depende de um loader ELF compatível em `127.0.0.1:9021` (elfldr) para enviar o payload residente. Stack que fecha/muda essa porta pode abrir o ícone e mesmo assim falhar na etapa do payload.
- Pasta ShadowMountPlus e ELF solto são **plano B técnico** para diagnóstico/desenvolvimento. O caminho do Miguel continua sendo um único PKG.

## Matriz kstuff

| Variante / versão | Firmware | FPKG/FSELF para a LUNA | Ordem de carga | Prontidão | Riscos conhecidos | Status para a LUNA |
|---|---|---|---|---|---|---|
| **ElKerninoStuff 0.1.0** (Fenix46) | 14.23 retail | FPKG P2 + FSELF P3 no-TF | exploit/loader → ElKerninoStuff → ShadowMountPlus → nanodns → ftpsrv | `FPKG patch installed successfully` | Estreia experimental; um título verificado | **Comprovado pelo autor** para Minecraft `PPSA17221` 01.059.000 em 14.23; **pendente** para LUNA |
| **ElKerninoStuff 0.1.1** | 14.23 | + FPKG debug-signed | idem | idem | Corrigiu crash de startup ligado a SDK antigo sem perfil 14.23 | **Declarado**; pendente LUNA |
| **ElKerninoStuff 0.1.2** | 14.20, 14.22, 14.23 | FPKG/FSELF no-TF | idem | idem | Rest Mode com FPKG suspenso travava em 14.23 nas 0.1.1/0.1.2 | **Declarado**; rest mode pendente na época |
| **ElKerninoStuff 0.1.3** | 14.00, 14.10, 14.20, 14.22, 14.23, 14.40, 14.42 | + PS4 fPKG; bootstrap pré-14.00 removido | idem | idem | Issue oficial: jogos retail comprados crashavam em 14.23/14.42 só com kstuff | **Declarado**; pendente LUNA |
| **ElKerninoStuff 0.1.4** | 14.00–14.42 | idem + fastrace | idem | idem, patch ~20,2 s no relato do autor do PR | Medição sem retries; faixa listada como testada pelo projeto | **Comprovado pelo autor** em retail; pendente LUNA |
| **ElKerninoStuff 0.1.5** | 14.00–14.42 | idem + fix PS4 remount `0x80020060` | idem | idem | Wake com FPKG aberto confirmado em 14.42 e generalizado; 14.20 marcado não verificado | **Comprovado 14.42 / declarado demais / pendente 14.20 e LUNA** |
| **ElKerninoStuff 0.1.6** | 14.00–14.42 | idem + trophy gate 14.xx | ElKerninoStuff → shadowmountplus → nanodns → ftpsrv | idem | Issue oficial em 14.23: freeze/crash ao abrir jogo após Rest Mode; mesmo conjunto com kstuff-ng v1.06 funcionou naquele console | **Comprovado** boot + patch FPKG em 14.23; estabilidade **contestada**; pendente LUNA |
| **ElKerninoStuff 0.1.7** | Perfis 14.00–14.42; alvo primário 14.23 retail | FPKG P2 + FSELF P3 no-TF, ASLR previsível, NPDRM ioctl, fix DLC/RIF PS4 | ElKerninoStuff → shadowmountplus → nanodns → ftpsrv | `FPKG patch installed successfully`; welcome não basta | README ainda chama no-TF de experimental; bugs compartilhados com v1.06 incluem licença expirada CE-100096-6 em 14.23, deadlock `mountppfs()` error=22 e relatos de GTA VI | **Comprovado pelo autor** FPKG/Minecraft e DLC PS4 em 14.23; demais títulos/firmwares e LUNA **declarados/pendentes** |
| **kstuff-ng v1.05** (EchoStretch) | 1.00–13.60 | FPKG/FSELF antigo | kstuff-ng → shadowmountplus → nanodns → ftpsrv | `FPKG patch installed successfully` | **Não cobre 14.xx** | **Incompatível com 14.23** |
| **kstuff-ng v1.06 `kstuff.elf`** | ≤13.60 | FPKG/FSELF | idem | idem | Arquivo errado para 14.xx; release diz que ≤13.60 ainda não tinha teste em console e manda voltar à v1.05 se der problema | **Não usar em 14.23** |
| **kstuff-ng v1.06 `kstuff-14xx.elf`** | 14.00, 14.10, 14.20, 14.22, 14.23, 14.40, 14.42 | PS5/PS4 FPKG, FSELF, jogos licenciados 14.xx, `mprotect` p/ homebrew, debug RIF | kstuff-ng → shadowmountplus só se necessário → nanodns → ftpsrv | `FPKG patch installed successfully` | Nenhum arquivo confere firmware; autoloader com arquivo errado quebra; Rest Mode confirmado só 14.00/14.42, **não confirmado 14.23**; 14.20/14.22/14.23/14.40 pouco testados; GTA VI crasha para alguns em 14.10/14.23; multi-PKG DLC não funciona; speedup ausente 14.20+ | **Declarado** para 14.23; **pendente** para LUNA |
| **kstuff-ng main pós-v1.06 unificado** | README declara 1.00–14.42 num `kstuff.elf` | FPKG/FSELF TF + no-TF | idem | idem | Unificação ainda draft/aguardando testes ≤13.60 segundo tracking oficial; README de main não é release | **Declarado/pendente**, não tratar como release testada |
| **kstuff-lite 1.11 / 1.11-opt** | Release declara 1.00–13.60 | FSELF/NPDRM; FPKG só até 11.40 + fix 11.60 | Não especificada na fonte consultada | Não documentada na fonte consultada | Sem caminho no-TF 14.xx | **Incompatível com FPKG em 14.23** |
| **eymenhuda/kstuff-ng-fastrace** | 14.00–14.42 no-TF | Herda Fenix46 + race rápida | kstuff primeiro | `FPKG patch installed successfully` ~20,2 s | Otimização já incorporada ao ElKerninoStuff 0.1.4+; fork redundante | **Comprovado pelo autor** em retail; sem ganho novo para LUNA |
| **funniman23/kstuff-ng-fastrace** | Declara 1.00–14.42, arquivos separados | Herda v1.06 | Herdada v1.06 | Herdada | Fastrace não remedido na base v1.06 segundo README citado | **Declarado/pendente** |
| **mja00/kstuff-ng `feat/14.00-no-tf`** | 14.00/14.10 originalmente | FPKG/FSELF no-TF experimental | — | — | Origem histórica; issue de GTA VI `PPSA01547` em PS5 Pro 14.10 sem reprodução fechada | **Experimental/pendente**; absorvido por Fenix46/v1.06 |
| **Builds pré-compiladas não mantidas** | Variável | Variável | — | — | Sem manutenção/endorsement dos autores | **Não recomendado** |

Fontes primárias principais: `https://github.com/Fenix46/kstuff-ng-14.xx`, `https://github.com/Fenix46/kstuff-ng-14.xx/releases`, `https://github.com/Fenix46/kstuff-ng-14.xx/issues/37`, `https://github.com/EchoStretch/kstuff-ng/releases/tag/v1.06`, `https://github.com/EchoStretch/kstuff-ng/releases/tag/v1.05`, `https://github.com/EchoStretch/kstuff-lite`, `https://github.com/eymenhuda/kstuff-ng-fastrace`.

## HEN, ShadowMountPlus, gerenciadores e elfldr

| Peça | Papel para a LUNA | Firmware/condição | Ordem / prontidão | Risco | Status |
|---|---|---|---|---|---|
| **etaHEN clássico** | Pode fornecer kstuff/FPKG em firmwares antigos suportados; não é a rota comprovada do 14.23 | Sem declaração oficial localizada para 14.23 | Exploit → etaHEN/kstuff → app | Fork não oficial cobre 11.00–13.60; build experimental 14.x aceita só 14.00/14.10, mantenedor não testou o ELF reconstruído e ele não embute/carrega kstuff; não empilhar HEN nem segundo kstuff | **Não aplicável/pendente em 14.23** |
| **AniketosHEN 2.1.3** | Fork etaHEN/OnionHEN; só ajuda se o kstuff embutido/override estiver ativo e FPKG-ready | Preferido/testado pelo mantenedor em 13.60; 14.00–14.42 com kstuff desativado por padrão na fonte consultada; offsets 14.23–14.42 não testados pelo mantenedor | Exige elfldr externo 9021 na primeira etapa; startup `util → kstuff → daemon`; loader interno pode ficar em 9020 e 9021 pode não permanecer | Se kstuff estiver desativado em 14.xx, PKG fake-signed não abre; se 9021 fechar/mudar, o launcher da LUNA não envia o payload | **Pendente/condicional** |
| **ShadowMountPlus** | Registra pasta homebrew `/data/homebrew/` e pode instalar/desinstalar; para PKG já instalado, não deveria ser necessário para abrir o tile | Forks 14.xx declaram 14.00–14.23 e offsets até 14.42 conforme versão | Fontes divergem: kstuff-ng recomenda kstuff → SMP; README do SMP mostra SMP → delay → kstuff. Escolher a ordem do orquestrador adotado e não misturar listas | Pasta duplicada `PPSA51258` + PKG pode gerar tile/registro errado; README ainda exige literalmente kstuff-lite v1.07+, equivalência com kstuff-ng/ElKernino em 14.xx não afirmada pelo SMP; web UI 10101 sem autenticação, só LAN confiável | **Declarado**; papel principal é não atrapalhar |
| **Prospero Manager v1.2.2** | Instalar o `.pkg`, revisar título/versão e desinstalar | Declarado compatível até 14.42, incluindo 14.23 | Depois do desbloqueio/kstuff pronto para abrir; instalação sozinha não prova abertura | Instalar ≠ abrir; conferir título/versão antes de confirmar; não deixar autoload concorrente com Payload Manager/HEN | **Declarado**; LUNA pendente |
| **Payload Manager / pldmgr** | Carregar payloads/autoload na ordem certa | Depende do stack | kstuff primeiro, esperar `FPKG patch installed successfully`, depois ShadowMountPlus; autoload pode precisar delay longo porque o patch demora | Não é instalador de PKG; delay curto pode abrir app antes do patch; elfldr na lista só no fim/com delay porque recarregar substitui o loader; autoload duplicado com Prospero gera duplicidade | **Declarado/operacional** |
| **elfldr** | Recebe o payload residente da LUNA em `127.0.0.1:9021` | Loader do stack desbloqueado | Precisa estar vivo quando o ícone da LUNA abre | Não recarregar elfldr por cima do que já escuta em 9021; porta fechada/loader privado 9020 faz o app abrir e falhar ao iniciar o payload; padrão loopback é comprovado em outros homebrews, não na LUNA | **Declarado**; LUNA pendente em cada stack |

Fontes primárias principais: `https://github.com/etaHEN/etaHEN`, `https://github.com/Andrew-dll/AniketosHEN_2.0`, `https://github.com/drakmor/ShadowMountPlus`, `https://github.com/Fenix46/ShadowMountPlus-14.23`, `https://github.com/notmaj0r/ProsperoMgr`, `https://github.com/ps5-payload-dev/elfldr`.

## Como diferenciar a falha sem adivinhar

| Sintoma | Leitura mais provável | O que fotografar/guardar | Próximo passo seguro |
|---|---|---|---|
| PKG instala, ícone não abre ou volta sem mensagem da LUNA | kstuff ausente, FPKG não pronto, arquivo de kstuff errado, HEN sem kstuff ou variante incompatível. O launcher nem executou, então a LUNA não consegue diagnosticar de dentro | Nome/versão/arquivo do kstuff, foto da mensagem de prontidão ou da falha, firmware | Reboot limpo, um kstuff só, esperar `FPKG patch installed successfully`, abrir de novo. Não reinstalar várias vezes |
| Apareceu welcome, mas não `FPKG patch installed successfully` | FPKG ainda não pronto ou patch falhou | Foto das duas notificações e tempo de espera | Esperar o patch terminar; se vier `FPKG patch installation failed. FPKG is disabled.`, tratar como kstuff, não como LUNA |
| LUNA abre e avisa que elfldr não responde em 9021 | App/FSELF foi aceito, mas o loader ELF não está vivo na porta esperada | Foto da notificação, stack usado, ordem de payloads | Conferir elfldr/Payload Manager; em stack tipo AniketosHEN, confirmar se 9021 continua aberto depois do boot |
| LUNA abre, payload é enviado, mas a tela de teste não sobe | Payload crashou, bridge não subiu, porta ocupada/antiga, sandbox/loopback ou incompatibilidade de firmware/SDK | Foto da notificação, etapa, diagnóstico exportado se houver, logs do stack | Fechar app pelo botão PS, reboot limpo e testar uma vez; pasta/ELF só como plano B técnico para separar app de payload |
| Tela de teste abre, mas teclado/mouse/virtual falham | Já passou de kstuff/FPKG/elfldr; problema é USB/HID/virtual/perfil | Diagnóstico da tela, foto da etapa, modelo/conexão dos dispositivos | Seguir o autoteste da LUNA; não trocar kstuff por causa disso sem evidência |
| GTA não abre ou crasha depois da LUNA pronta | Pode ser launch/title/versão ou instabilidade conhecida de GTA VI em 14.10/14.23 nas duas linhagens de kstuff | Title ID/versão do GTA, foto do erro, se o GTA abre sozinho sem LUNA | Testar GTA isolado e LUNA isolada antes de culpar um dos dois |

## Regras de suporte da LUNA

1. **Suporte amplo honesto:** mirar o contrato kstuff-ng/FPKG, não um fork só. ElKerninoStuff e kstuff-ng v1.06 14xx são os dois candidatos reais em 14.23.
2. **Sem promessa literal de “tudo”:** firmware, arquivo do kstuff, loader, Rest Mode, modelo do console e versão do GTA mudam o resultado. A matriz separa comprovado, declarado e pendente.
3. **Um kstuff por boot** e ordem fixa: exploit/loader → kstuff → esperar prontidão FPKG → ShadowMountPlus se necessário → gerenciador/app.
4. **Sem duplicidade:** antes do teste do PKG, tirar do caminho, com backup, pasta/tile antigo `PPSA51258` que possa competir com o PKG.
5. **Rest Mode em 14.23 é pendente** nas duas linhagens para este uso. Primeiro teste sem depender de wake com app/GTA aberto; save/backup antes.
6. **GTA VI em 14.23 tem relatos de crash para alguns** nas fontes primárias. Compatibilidade da LUNA não se infere do GTA, nem o contrário.
7. **Fallback pasta/ELF é técnico**, para separar “PKG não abre” de “payload não sobe”. Não é o caminho principal do Miguel nem substitui o PKG.
