# Revival Diagnostic v0.2
Cliente independente de consulta para Nintendo Switch, exclusivamente para uma API HTTPS de laboratório próprio e dados fictícios. Não é um adaptador FIFA ou EA/Nintendo, não injeta código e não usa ativos de jogos.

## Telas
Clube, carteira, inventário, elenco, temporada, integridade. Esquerda/direita muda a página, cima/baixo rola, A atualiza, + sai. Somente GET. O servidor v0.2 mantém as rotas v1, adiciona seis rotas fixas /lab/v2/{club,wallet,inventory,lineup,season,audit} com texto ASCII limitado a 8192 bytes, e restringe autenticação/peer ao laboratório. O servidor e o banco são temporários e independentes. A fixture tem 13 jogadores fictícios (11 titulares, 2 reservas), 300 moedas sem valor real, 7 pontos e um pack fictício disponível.

## Uso no Redmi
Descompacte em uma pasta separada no Termux. Execute na raiz:
```
python lab/tls_lab.py --bind IP_PRIVADO_REDMI --peer IP_PRIVADO_SWITCH --out "$HOME/storage/downloads/revival-v02-$(date +%s)"
```
Use os IPs locais confirmados, mesma rede privada. A sessão dura 60 minutos. Copie apenas ca.pem e client.conf gerados para /switch/revival-diagnostic-v02/ junto ao NRO v0.2. Não compartilhe client.conf (token). Não instale CA global. Pare com Ctrl+C e remova os arquivos temporários depois. O NRO v0.1 e o servidor original não são alterados. O servidor novo só aceita leitura.

## Validação
O teste novo em host verifica as seis páginas, isolamento de contas, métodos permitidos, autenticação e comunicação efetiva do C com o Python. Veja lab/results-v02.txt. Compilação Switch usa devkitPro/libnx e libcurl; execução física ainda precisa ser validada para v0.2.
