# LUNA KBM VI — prompts padrão PC, inject reversível e menu sobre o jogo

Data: 2026-12-28. Escopo: pesquisa/documentação e implementação verificável na
VM. Nada foi escrito no PS5. Nenhum binário de terceiros foi baixado/executado.

## Fronteira sobre GTA vazado/pirata

Miguel pediu pesquisa profunda em códigos/emuladores feitos para GTA vazado.
Limite aplicado: **não baixar, usar, copiar ou redistribuir build, código,
assets ou dados vazados/piratas**. A LUNA só usa fontes públicas legítimas,
documentação, repositórios licenciados, especificações e comportamento
observável no console do usuário. Se uma fonte não tem licença/proveniência
clara, ela vira no máximo ideia de comportamento a reimplementar; código e
assets não entram.

## Padrão PC dos prompts/ações

Objetivo do Miguel: seguir o padrão dos GTAs de PC.

| Ação | Tecla LUNA | Estado no perfil `gta6.json` |
|---|---|---|
| Andar | WASD | movimento analógico esquerdo |
| Correr | Shift esquerdo | `run` → L3 |
| Entrar/sair do carro | F | `vehicle` → TRIANGLE+MODE_TOGGLE |
| Interagir/pegar item | E | `interact` → TRIANGLE |
| Roda/equipamento de armas | Tab segurado | `holster` → L1; segurar abre equipamento/roda conforme o jogo |
| Mapa/touchpad | M | `map` → TOUCHPAD |
| Pular | Espaço | `jump` → CROSS |
| Mirar/atirar | botão direito/esquerdo | L2/R2 |
| Cobertura | Q | `cover` → R1 |
| Corpo a corpo | R | `melee` → SQUARE |

A legenda segura da LUNA deve mostrar esse padrão PC, não inventar prompt
dentro do GTA. Trocar o ícone que o jogo desenha é outra camada, abaixo.

## Inject para substituir prompts: rota segura por title/versão

Veredito: **não injetar prompt em versão desconhecida**. A rota aceitável é
em camadas, reversível e com fallback sem injeção:

1. **Identificar antes de escrever:** title ID, versão exata do GTA, firmware,
   modelo do PS5 e hash/assinatura dos bytes alvo em memória. Sem par
   title+versão conhecido, não escreve.
2. **Assinatura antes de patch:** conferir bytes esperados, cave vazia ou
   própria, magic/state zerado e tamanho do trecho. Se qualquer byte divergir,
   abortar e manter só legenda LUNA.
3. **Não sobrescrever arquivos originais:** nada de editar `data.rpf`,
   `eboot.bin`, saves ou assets do jogo no lugar. Preferir patch em memória
   reversível, overlay/mount somente leitura comprovado ou cópia separada com
   backup/hash e restauração testada.
4. **Um prompt por vez:** primeiro △→F em uma tela conhecida; validar foto,
   crash, save/load, troca de perfil e retorno. Só depois E/Tab/Shift etc.
5. **Fallback imediato:** se assinatura falhar, jogo atualizar, title mudar ou
   prompt ficar errado, desligar inject e voltar para legenda/mapa visual da
   LUNA sem perder teclado/mouse.
6. **Registro por versão:** cada par title+versão ganha linha própria:
   comprovado/declarado/pendente, assinatura, offset relativo somente se
   derivado legitimamente, teste feito e reversão. Offset de fonte vazada ou
   sem licença não entra.

O que falta para sair do plano: listagem somente leitura da build do Miguel,
title ID/versão exatos e prova de onde os prompts são desenhados nessa build
(Scaleform/GFx, textura, fonte ou UI nativa). Sem isso, inject seria chute.

## Menu sobre o jogo

Ideia nova do Miguel: clicar o touchpad três vezes bem rápido.

Implementado na VM (v9):

- Detector puro `kbm_luna_triple_tap_edge`: 3 bordas dentro de 0,9 s, gaps de
  até 0,45 s; segurar ou apertar devagar não dispara; reseta após disparar.
- No teclado, M é o touchpad do perfil (`map` → TOUCHPAD), então **M 3×
  rápido** é o equivalente ao triple-touchpad. Os dois primeiros toques ainda
  são touchpad/mapa; o terceiro é suprimido do jogo e abre o menu LUNA.
- Configurável em `menu_hotkey`: `all` (padrão novo: triple touchpad/M + F11
  + Ctrl+Alt+M), `triple_touchpad`, `both`, `f11` ou `ctrl_alt_m`.
- Ao disparar, a LUNA agenda a tela `/test` no navegador do PS5 e notifica
  “menu de sensibilidade, mapeamento e teste”. A tela tem sliders,
  remapeamento rápido, autoteste, compatibilidade e ajustes completos.

Overlay nativo sobre o GTA: **não provado** nesta linha. Sem prova de overlay
gráfico homebrew estável no fw 14.23 com o GTA em foreground, a entrega
honesta é menu LUNA por hotkey/browser/notificação + ajustes ao vivo por
Ctrl+Alt+setas/PageUp/PageDown. Não inventar overlay, não pausar o jogo à
força e não prometer L1+touchpad físico enquanto o DualSense físico estiver
desligado no fluxo KBM.

## Próxima prova no console

Quando houver PKG e Miguel testar: abrir GTA, apertar M 3× rápido e confirmar
se o menu abre sem fechar o jogo, se o mapa não fica preso, se voltar ao GTA
mantém teclado/mouse e se sensibilidade/remapeamento aplicam. Registrar
title ID/versão e foto/vídeo curto se falhar.
