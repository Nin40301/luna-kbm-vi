# Exp1 — Toast do sistema com ícone (`iconUri`) — desenho + roteiro

**Objetivo:** provar se o SceShellUI do FW 14.23 exibe **um** toast com
miniatura de ícone nosso sobre o jogo, e qual URI ele aceita. Toast é
complemento (aviso de troca de modo), **não é HUD**: duração curta
(~3–5 s, config do usuário), canto/layout fixos, 1 thumbnail + texto.
Reenviar a cada poucos segundos para "simular HUD" está proibido neste
desenho (fila/som/flicker).

**Estado:** desenho apenas. Nenhum binário foi criado/baixado nesta parte;
implementar o disparo é fase aprovada separada (agente de payload), depois
do Exp0 e com aprovação de Miguel.

## Desenho (o que o payload diagnóstico faria)

- Mecanismo citado nas auditorias 06/08: `sceKernelSendNotificationRequest`
  / `libSceNotification`, estrutura `SceNotificationRequest` com
  `message[1024]`, `uri[1024]` e `use_icon_image_uri = 1`. Conferir a
  assinatura exata na fonte oficial/SDK disponível **antes** de codar —
  não confiar em offset de memória de auditoria.
- Ícone: PNG rasterizado do nosso `assets/icons-v22/key_f.svg`
  (ex.: `key_f.png`), tamanho a provar (começar 128×128 e 256×256).
  Nenhum asset Rockstar/Kenney.
- Variantes de URI a testar, **uma por vez**, 1 toast cada:
  1. `file:///data/.../key_f.png` (caminho que Miguel aprovar/mostrar antes)
  2. `http://127.0.0.1:8099/icons/key_f.png` (exigiria rota nova no http —
     só se a variante 1 falhar e Miguel aprovar)
- Texto do toast: curto e por contexto, ex. `Modo carro: W Acelerar · S Frear · F Sair`.
- Rate limit no desenho final: no máximo 1 toast por troca real de camada,
  com cooldown; nunca em loop.

## Roteiro (quando aprovado)

1. Pré-condições do `README.md` (backup, foto, offline, um experimento/boot).
2. GTA no **menu principal** (sem carregar save para jogar). Disparar
   **1 toast** da variante 1. Foto da TV; anotar se o ícone apareceu,
   tamanho, posição e tempo até sumir.
3. Se o ícone não aparecer mas o texto sim: registrar (URI/formato
   recusado) e só então, se aprovado, testar a variante 2 em outro boot.
4. Simular 3 trocas de modo espaçadas e conferir que não vira spam/fila.
5. Fechar o GTA sem salvar; home responsiva; foto final.

## Passa / falha / stop

- **Passa:** ícone nosso visível no toast sobre o menu do GTA, some sozinho,
  sem erro, sem fila nas 3 trocas.
- **Falha:** ícone ausente/quebrado nas duas variantes, toast suprimido em
  jogo, ou duração inútil → toast fica só texto (ou sai); `/hud` segue.
- **Kill/reversão:** toast é transitório; nada residente. Reversão completa
  inclui **apagar o PNG do ícone** (`key_f.png`) do caminho aprovado onde
  ele foi colocado (ex.: `/data/.../key_f.png`), conferir que o arquivo
  sumiu e que nenhum toast novo referencia a URI; se a variante HTTP foi
  usada, remover também a rota/arquivo servido. Se algo travar: fechar
  jogo, reboot completo, registrar e parar.
