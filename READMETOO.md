# Tarefas a realizar na 2.ª no projeto

* Divisão de tarefas — 2 pessoas
Pessoa A — Cliente e protocolo
Cliente

Responsável por tudo o que acontece do lado do cliente e pela definição do protocolo de comunicação.

Tarefa 1 — Protocolo partilhado
- [OK] Criar protocol.h.
- [OK] Definir os OP_CODEs (1 a 6).
- [OK] Definir os tamanhos das mensagens.
- [OK] Criar a struct da mensagem de connect.
- [OK] Implementar read_all() e write_all().
Tarefa 2 — Cliente (API)
- [OK] Implementar cloudIst_connect().
- [OK] Implementar cloudIst_disconnect().
- [OK] Corrigir a main do cliente.
- [OK] Implementar leitura de comandos de ficheiro ou stdin.
- [OK] Implementar E = sleep e Q/EOF = disconnect.
  
  
  Responsabilidade adicional
- [ ] Testar a comunicação cliente-servidor.
- [OK] Garantir que o cliente utiliza corretamente o protocolo.

Pessoa B — Servidor e DataCenter
Servidor

Responsável pela gestão das sessões, pedidos e recursos do DataCenter.

Tarefa 3 — Servidor, ciclo da anfitriã
- [OK] Implementar signal(SIGPIPE, SIG_IGN).
- [OK] Abrir o FIFO de registo.
- [OK] Implementar a leitura das mensagens de connect.
- [MEDIO] Abrir os FIFOs de request e response.
- [MEDIO] Enviar a resposta com as specs.
Tarefa 4 — Servidor, atender pedidos
- [ ] Criar serve_session().
- [ ] Implementar o switch dos OP_CODEs.
- [ ] Implementar os casos define, reserve, run e list.
- [ ] Tratar disconnect e EOF.
- [ ] Libertar as reservas não executadas ao terminar a sessão.
Tarefa 5 — Adaptar a lógica do DataCenter
- [ ] Guardar client_id nas reservas e VMs.
- [ ] Fazer o list devolver todas as VMs alocadas.
- [ ] Limitar a uma reserva por sessão.

Etapa 1.2 — Concorrência
Aqui faria uma divisão ligeiramente diferente, porque esta etapa depende bastante da integração entre cliente, servidor e DataCenter.

Pessoa A — Buffer produtor-consumidor
Concorrência

Tarefa 6
- [OK] Criar a struct do buffer circular.
- [OK] Implementar buffer_put().
- [OK] Implementar buffer_get().
- [OK] Implementar mutex e condition variables.
- [OK] Garantir os while à volta de pthread_cond_wait.
- [OK] Testar o buffer isoladamente.
  
  
Pessoa B — Threads e sincronização
Concorrência
  
  Tarefa 7
- [ ] Criar as threads trabalhadoras.
- [ ] Implementar o ciclo buffer_get().
- [ ] Abrir os FIFOs e responder ao connect.
- [ ] Chamar serve_session().
- [ ] Adicionar mutexes ao DataCenter.
- [ ] Verificar as proteções já existentes.

Tarefa comum — Limpeza da main atual
Esta parte é pequena, por isso sugiro que seja feita pela Pessoa B, no início, antes de começar a implementar o servidor:
- [OK] Remover ThreadData, thread(), next, next_lock, files, num_files, input_dir, max_threads e free_input_files.
- [OK] Remover o unlink e mkfifo do exit(1) sem mensagem e usar perror.
- [OK] Verificar argc != 8 antes de datacenter_init.
- [OK] Manter o wait + treatChild.

Ex2
Pessoa A — Protocolo, Parser e Cliente

Tarefa 1 —  Atualizar o protocolo e o buffer (io.h, buffer.h, api.c)

[OK] Adicionar pid_t pid à mensagem de connect no protocolo e à struct ConnectRequest no buffer.h.
[OK] Atualizar cloudIst_connect() no api.c para enviar getpid() ao servidor.
[OK] Adicionar unsigned int timeout à struct Reservation (no datacenter.h).
[OK] Atualizar cloudIst_reserve() no api.c para enviar o campo timeout logo após o cabeçalho/itens da reserva.

Tarefa 2 — Parser e sinal no cliente (parser.c, client.c)

[OK] Atualizar parse_reserve() para ler o argumento adicional <TIMEOUT> (unsigned int) no comando R.   
[OK] Criar uma flag global volatile sig_atomic_t timed_out = 0; e registar um handler para SIGUSR1 no arranque do cliente (com sigaction ou signal).
[OK] No handler de SIGUSR1, ativar a flag (ou escrever diretamente com write(STDERR_FILENO, ...) para ser async-signal-safe).
[OK] No ciclo principal do client.c, verificar se timed_out == 1: imprimir mensagem de erro no stderr, chamar cloudIst_disconnect() e terminar o cliente.   

Pessoa B — Servidor, DataCenter e Timeout

Tarefa 3 — Receber pid e timeout no servidor (server.c)

[ ] Na tarefa anfitriã, ler o pid do cliente na mensagem de connect e guardá-lo no ConnectRequest.
[ ] Na trabalhadora, guardar o client_pid associado à sessão/reserva do cliente.
[ ] No case OP_RESERVE, ler o timeout enviado pelo cliente e guardá-lo na respetiva Reservation.

Tarefa 4 — Controlo de tempo e sinais (datacenter.c)
[ ] Quando uma reserva arranca (OP_RUN / datacenter_execute), lançar uma thread monitora (ou registar o tempo de início) para vigiar a duração dessa reserva até ao limite timeout.
  Se todas as VMs da reserva terminarem antes do timeout, a monitorização encerra normalmente sem enviar sinais.
  Se o timeout for ultrapassado:
[ ] Enviar SIGTERM aos PIDs de todas as VMs dessa reserva ainda em execução.
[ ] Esperar 2 segundos (sleep(2)).
[ ] Enviar SIGKILL às VMs dessa reserva que ainda não tenham terminado.[ ] Enviar kill(client_pid, SIGUSR1) para notificar o processo cliente.


Integração e Testes (Ambos)

Tarefa 5 — Validar cenários de timeout

[ ] Caso normal: Reserva com timeout folgado (ex: 10s) e VM rápida (ex: 2s) — a VM termina sozinha e o cliente não recebe SIGUSR1.
[ ] Caso SIGTERM: Reserva com timeout curto (ex: 2s) e VM demorada (ex: 10s) que aceita SIGTERM — o servidor mata a VM aos 2s e o cliente recebe SIGUSR1, imprime no stderr e desliga-se.   
[ ] Caso SIGKILL: VM que ignora SIGTERM — confirmar que o servidor espera mais 2 segundos e a força a terminar com SIGKILL antes de avisar o cliente.   