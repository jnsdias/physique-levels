# Physique Levels

*[English](README.md)*

Um mod de GTA VI que faz o treino de força aparecer no corpo. No jogo, os níveis de força do Jason e da Lucia são muito parecidos. Com este mod, cada nível tem um corpo claramente diferente, mas ainda natural.

![Jason, níveis de força 1 a 4: o jogo em cima, o mod embaixo](docs/jason.jpg)

![Lucia, níveis de força 1 a 5: o jogo em cima, o mod embaixo](docs/lucia.jpg)

A mesma roupa, luz e peso nas duas linhas. O jogo está em cima, o mod embaixo.

- **O nível 1** é um pouco mais magro que o do jogo.
- **Do nível 2 em diante**, braços, ombros, peito, costas e pernas crescem além do corpo original em todos os níveis.
- **O quinto nível da Lucia** é o mais forte de todos. O Jason tem quatro, como no jogo.
- **O peso também aparece:** os quatro pesos são diferentes em cada nível de força, e um personagem pesado continua forte.
- O corpo é o mesmo na rua, no guarda-roupa e nas cenas.

O mod só muda a aparência. Força, saúde, treino e o seu save ficam como estão. Ao desligar, para um deles ou para os dois, o corpo original volta na hora.

## Não use com outros mods de corpo

Use só um mod que mude o corpo do Jason e da Lucia. Modmee Character Editor, Heavy Weight, BodySurgery e parecidos mexem nos mesmos valores, e um desfaria o que o outro faz. Se o Physique Levels perceber outro mod desses, ele avisa uma vez na tela.

## Requisitos

- GTA VI **1.0.2.1**
- Um destes carregadores de mods:
  - [VISE](https://github.com/letilav0/VISE) 1.1.0 ou 1.2.2
  - [Kerosene](https://github.com/ACDevkit/Kerosene) 0.15.0

Testado no LarpMoreBetter 0.8.1 e, com o VISE, no Tequila 1.1.0 (Native). Salve o jogo antes de experimentar. Em outra versão do jogo, a versão do VISE fica desligada.

## Instalação

Instale só uma das duas versões.

**VISE:** extraia o `PhysiqueLevels-VISE-1.1.0.zip` na pasta onde fica a pasta `plugins` do VISE, para ficar `plugins/PhysiqueLevels.asi`. No LarpMoreBetter 0.8, é a pasta `bin`.

**Kerosene:** extraia o `PhysiqueLevels.asi` do `PhysiqueLevels-Kerosene-1.1.0.zip` na sua pasta `mods`, ao lado do `Kerosene.asi`.

Para desinstalar, feche o jogo e apague o `PhysiqueLevels.asi`. No VISE, apague também a pasta `plugins/PhysiqueLevels`, se ela existir.

## Como usar

Não há nada para configurar: depois de instalado, o mod já fica ligado e acompanha o seu treino sozinho.

O Jason e a Lucia têm cada um o seu botão, então dá para usar em só um deles: **Clearer Levels: Jason** e **Clearer Levels: Lucia**, no menu do VISE, em **Extensions > Physique Levels**, ou no menu do Kerosene, em **Addons > Physique Levels**. A escolha fica guardada.

## Bom saber

- O corpo muda quando a força ou o peso chega a um novo nível, e não um pouco a cada treino.
- A definição dos músculos na pele é a do próprio jogo.
- Outros personagens nunca são alterados.
- Se algo der errado, os detalhes ficam no `vise.log` (VISE) ou no `ViceHook.log` (Kerosene).

## Desenvolvimento

`python build.py [zig]` monta as duas versões, roda os testes em um jogo simulado e gera os zips em `dist`. Precisa do [Zig](https://ziglang.org/download/) 0.17.

## Créditos

- Ideia e mod: Jonas
- [Kerosene](https://github.com/ACDevkit/Kerosene): os nomes das partes do corpo e a interface de addons
- [ViceHook](sdk/LICENSE-ViceHook.txt), de Ethan Aldrich: como chegar ao corpo dentro do jogo
- [VISE](https://github.com/letilav0/VISE): a interface de plugins

[Licença MIT](LICENSE). As licenças dos projetos acima estão em `sdk`.
