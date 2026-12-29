# Exp0 — `/hud` em PiP / "Fixar ao lado" na TV (sem risco)

**Objetivo:** provar se a legenda dinâmica `/hud` fica visível na própria TV,
ao lado do GTA, sem perder foco de entrada do teclado/mouse. É o fallback
na mesma tela enquanto overlay nativo não é provado — não é substituição do
prompt do jogo (a faixa é opaca e lateral, ~20–25% da tela).

**Pré-condições:** regras do `README.md` (backup, foto, offline). LUNA v22
rodando; saber o IP do PS5 na rede local (porta 8099).

## Roteiro executável

1. No celular/PC, abrir `http://IP-PS5:8099/hud` e confirmar: camada atual,
   teclas grandes, W = Acelerar / S = Frear no carro, aviso manual se END
   estiver ativo. Foto.
2. Entrar/sair do carro, moto, bicicleta e passageiro (ou ciclar END sem
   detecção) e conferir a troca de contexto no `/hud` em ~1 s. Anotar
   qualquer camada errada (moto ≠ bicicleta; passageiro sem W/S atirando).
3. No PS5, abrir o navegador/applet web pela rota que Miguel já usa,
   carregar a mesma URL `/hud` e acionar **"Fixar ao lado" (Pin to Side)**,
   se o FW 14.23 oferecer. Foto da TV inteira com GTA + faixa.
4. Com a faixa fixada, jogar 2 min a pé e 2 min de carro: teclado/mouse
   continuam respondendo? A faixa cobre mira/minimapa? Legível do sofá?
5. Desfixar/fechar a faixa e confirmar volta ao jogo em tela cheia.

## Passa / falha

- **Passa:** faixa visível sobre/ao lado do GTA, contexto troca certo,
  entrada KBM sem perda de foco, legível em foto, fechar restaura.
- **Falha (registrar, sem insistir):** "Fixar ao lado" não existe/não aceita
  URL LAN no 14.23, jogo perde foco, faixa cobre área crítica ou ilegível.
  Nesse caso `/hud` segue como segunda tela (celular/PC) — resultado válido.

**Kill/reversão:** fechar a faixa/aba. Nada é instalado, nada persiste.
**Stop:** qualquer instabilidade da home ao abrir o applet → fechar e parar.
