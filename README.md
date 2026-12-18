# Build isolado do Revival Diagnostic NX

Kit de CI para compilar somente o cliente independente previamente desenvolvido. Não inclui servidor anterior, autenticação real, certificados, tokens, dados de usuário, binários de jogo ou arquivos FIFA. O código C é idêntico à versão de fonte anterior.

A workflow manual Build independent diagnostic NRO usa a imagem oficial devkitpro/devkita64:latest e runners GitHub Actions. Ela compila o NRO, verifica máquina AArch64 no ELF, assinatura NRO0 do artefato, produz SHA-256 e entrega os arquivos como artifact. A imagem com tag latest não está fixada por digest; a versão de toolchain deve ser registrada quando o build rodar.

## Em repositório novo e separado
Somente após autorização do proprietário, adicione os três arquivos preservando os caminhos source/main.c, Makefile e .github/workflows/build-nro.yml. Em Actions, selecione a workflow e Run workflow. O repositório não deve conter outros projetos. Runners padrão em repositórios públicos são gratuitos conforme documentação GitHub; não publique sem autorização. Em repositório privado é necessário conferir a franquia e manter gastos bloqueados.

## Estado
A máquina atual não tem devkitA64, docker ou pacman. Não existe NRO gerado neste pacote, a workflow não foi enviada ou executada e o hardware não foi validado. A validação do formato não equivale à execução física.
