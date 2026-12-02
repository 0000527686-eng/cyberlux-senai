# CYBERLUX — Sistema Inteligente de Iluminação para Vias de Mineração

**Escola:** (MG) SENAI Betim CETEM Maria Madalena Nogueira  
**Slogan:** *Inovação em Cada Luz*

---

## 1. O que o aplicativo faz

O **CYBERLUX** é uma aplicação desktop desenvolvida em **linguagem C** com interface gráfica própria em **OpenGL** (sem uso de GDI para desenho), criada para simular e demonstrar uma solução inteligente, móvel, adaptável e sustentável de iluminação para vias de mineração.

Ao abrir o programa, uma tela de boas-vindas animada (*fade-out* suave) apresenta a marca **CYBERLUX** enquanto a interface principal já é renderizada ao fundo.

---

## 2. Funcionalidades Principais

### Aba `Painel & Mapa` (Simulação em Tempo Real)
- **Simulação da Via de Mineração:** exibe uma via com veículo em movimento contínuo e **4 torres móveis de iluminação** com feixes de luz radiais.
- **Traçado Adaptável (`Rota A` / `Rota B`):** permite alternar o traçado da via em tempo real, reposicionando automaticamente as torres móveis para demonstrar adaptação às mudanças da mina.
- **Modo Serração / Neblina:** simula condições de baixa visibilidade aplicando camada de neblina sobre a via e ajustando a emissão luminosa das torres para maior penetração visual.
- **Sensor de Presença:** quando ativo, as torres reduzem a potência para `25%` em *standby* e sobem para `100%` automaticamente quando o veículo se aproxima, economizando energia.
- **Fonte Solar + Bateria / Bateria Reserva:** alterna a fonte energética e recalcula a autonomia estimada do sistema.
- **Telemetria em Tempo Real:** exibe barras de progresso animadas com **Consumo Atual (W)**, **Economia de Energia (%)**, **Visibilidade na Via (%)**, quantidade de torres em potência máxima e autonomia estimada (em horas).

### Aba `Especificacoes`
- Apresenta os **Benefícios Esperados** do projeto (melhoria da visibilidade, segurança para pedestres/operadores/veículos, redução de consumo, mobilidade, baixa manutenção e flexibilidade em áreas remotas).
- Apresenta as **Restrições / Requisitos** obrigatórios (não depender exclusivamente de instalações fixas, adaptar-se às vias, operar em baixa visibilidade, não comprometer a circulação e resistir ao ambiente de mineração).

---

## 3. Arquitetura Técnica

- **`gui_framework.h` / `gui_framework.c`:** framework GUI próprio em C com janela Win32 DPI-aware (`SetProcessDPIAware`) e renderização 2D via OpenGL (`GL_BLEND`, bordas arredondadas com anti-aliasing, brilhos radiais e widgets immediate-mode).
- **`arial_font.h` / `arial_font.c`:** leitor TrueType (`.ttf`) e rasterizador scanline com supersampling 8x8 que carrega `C:\Windows\Fonts\arial.ttf` diretamente para um atlas de textura OpenGL.
- **`cyberlux_logo.h`:** logo da **CYBERLUX** convertida em array de bytes RGBA embutido diretamente no executável (sem depender de arquivos externos em tempo de execução).
- **`main.c`:** lógica da simulação, telemetria, navegação por abas e tela de boas-vindas.
