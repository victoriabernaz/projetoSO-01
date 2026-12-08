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
- [MEDIO] Implementar a leitura das mensagens de connect.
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
- [ ] Testar o buffer isoladamente.
  
  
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