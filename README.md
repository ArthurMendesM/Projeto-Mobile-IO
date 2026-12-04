# Mobile I/O Manager

Sistema de gerenciamento concorrente de Entrada e Saída (I/O) desenvolvido em **C com Pthreads** para a disciplina de Sistemas Operacionais (UFSCar — Engenharia de Computação). O sistema utiliza um smartphone executando o aplicativo **phyphox** como dispositivo externo de aquisição de dados via rede Wi-Fi (API HTTP/JSON), armazenando as amostras em um buffer circular sincronizado para processamento concorrente e registro de métricas experimentais.

> **Aviso para a equipe:** Esta base do `README.md` foi criada junto com a infraestrutura do Integrante 1. Os **Integrantes 2 e 3** devem atualizar as seções marcadas com `[ATUALIZAR]` assim que adicionarem o cliente HTTP/JSON e a `main.c` final (com os comandos definitivos de compilação e execução dos experimentos).

---

## Arquitetura do Sistema

O projeto segue o modelo clássico **Produtor-Consumidor** com separação entre aquisição de dados e processamento:

1. **Mobile Device (`phyphox`):** Smartphone capturando dados do acelerômetro (eixos X, Y, Z) e expondo uma API REST local (`/get`).
2. **I/O Interface & Input Handler (`io_mobile.h/.c`):** Requisições HTTP periódicas (*Programmed I/O / polling*), parsing do JSON e envio de amostras pela thread produtora.
3. **Device Buffer (`tipos.h`, `buffer.h/.c`):** Buffer circular de tamanho configurável protegido por `pthread_mutex_t` e duas variáveis de condição (`naoCheio` e `naoVazio`), implementando duas políticas de gerenciamento:
   - **Política A — Blocking:** suspende o produtor quando o buffer está cheio até haver vaga disponível (zero perda de dados).
   - **Política B — Drop Oldest:** descarta a amostra mais antiga quando o buffer está cheio para inserir a nova sem bloquear o produtor.
4. **Consumer Threads (`consumidor.h/.c`):** Uma ou mais threads concorrentes que retiram amostras do buffer, calculam estatísticas (média, mínimo e máximo) e aplicam atraso configurável para simulação de sobrecarga.
5. **Statistics Module & Logger (`logger.h/.c`):** Contabiliza amostras recebidas, processadas, descartadas, bloqueios do produtor, tempo de execução e taxas (amostras/s), salvando os logs padronizados em disco.

---

## Estrutura de Arquivos

- `tipos.h` — Estruturas compartilhadas (`Amostra`, `PoliticaBuffer`, `Estatisticas`, `ConfigExecucao`).
- `buffer.h` / `buffer.c` — Buffer circular *thread-safe* com Mutex, Condition Variables e políticas *Blocking* e *Drop Oldest*.
- `logger.h` / `logger.c` — Geração de arquivos `.log` e utilitários portáveis de tempo (Windows/Linux).
- `mainTesteEstudante1.c` — Teste isolado de concorrência, sobrecarga e integridade do buffer/logger.
- `io_mobile.h` / `io_mobile.c` — Cliente HTTP para o phyphox, parser JSON e thread produtora.
- `main_exp1.c` —Teste de aquisição e execução do Experimento 1.
- `consumidor.h` / `consumidor.c` — *[Integrante 3]* Threads consumidoras e processamento das amostras.
- `main.c` — *[Integrante 3]* Aplicação principal integrada e bateria dos Experimentos 2, 3 e 4.
- `CMakeLists.txt` — Configuração de build via CMake (com vinculação automática de Pthreads).

---

## Pré-requisitos

### Computador
- Compilador C com suporte a **C11** e **Pthreads** (`gcc` no Linux ou MinGW-w64 / CLion no Windows).
- CMake 3.20+ (opcional, caso utilize CLion ou build via CMake).
- A comunicação HTTP foi implementada com sockets nativos,sem bibliotecas externas como libcurl.

### Smartphone
1. Instale o aplicativo gratuito **phyphox** (Android ou iOS).
2. Conecte o smartphone e o computador à **mesma rede Wi-Fi**.
   - **Dica:** Redes universitárias ou corporativas costumam bloquear comunicação direta entre dispositivos (*AP Isolation*). Caso ocorra erro de conexão, ative o **Hotspot (roteador Wi-Fi)** do próprio smartphone e conecte o computador a ele.
3. No phyphox, abra o experimento **Acelerômetro** (com ou sem g), toque no menu (`⋮`) e ative **Allow Remote Access** (*Permitir acesso remoto*).
4. Anote o endereço exibido no rodapé do app (ex.: `http://192.168.X.X:8080`) e inicie a coleta tocando no botão **Play**.

---

## Como Compilar e Executar

### 1. Teste Isolado da Infraestrutura (Integrante 1 — já disponível)
Via GCC no terminal:
```bash
gcc -std=c11 -Wall -Wextra -pthread mainTesteEstudante1.c buffer.c logger.c -o teste_estudante1
./teste_estudante1
### 2. Experimento 1 — Aquisição com Smartphone (Integrante 2)

Arquivos usados: `main_exp1.c`, `io_mobile.c`, `io_mobile.h`, `buffer.c`, `logger.c`.

A comunicação HTTP usa apenas sockets nativos (Winsock no Windows e sockets POSIX no Linux). Não é necessário instalar `libcurl` nem outra biblioteca de JSON.

**Compilação**

Linux / WSL:
```bash
gcc -Wall -Wextra main_exp1.c io_mobile.c buffer.c logger.c -o exp1 -lpthread -lm
```

Windows (MinGW):
```bash
gcc -Wall -Wextra main_exp1.c io_mobile.c buffer.c logger.c -o exp1.exe -lws2_32
```

```bash
./exp1 <IP_DO_CELULAR> <DURACAO_SEG>
```

Exemplo (coleta de 60 segundos):
```bash
./exp1 192.168.0.3 60
