# BIM Inspect

**Sistema de inspeção geométrica de elementos construtivos a partir de nuvens de pontos.**

O BIM Inspect é um protótipo de software desenvolvido para auxiliar o monitoramento da qualidade dimensional na construção civil. A aplicação processa nuvens de pontos tridimensionais, identifica a superfície predominante de um elemento construtivo e compara suas dimensões medidas com valores de referência informados pelo usuário.

O objetivo é auxiliar a identificação de divergências entre o projeto planejado (*as-planned*) e a geometria executada (*as-built*), contribuindo para o controle de qualidade e a documentação das inspeções.

---

## Funcionalidades

o  projeto atual oferece:

- **Importação de nuvens de pontos:** leitura de arquivos nos formatos `.XYZ`, `.TXT`, `.CSV`, `.PTS`, `.PCD` e `.PLY`.
- **Visualização tridimensional:** visualização interativa da nuvem de pontos, com rotação e zoom.
- **Identificação de planos:** utilização do algoritmo RANSAC para identificar a superfície predominante.
- **Extração de dimensões:** cálculo da largura, altura e desaprumo do elemento analisado.
- **Comparação dimensional:** comparação entre as medidas extraídas da nuvem e as dimensões de referência informadas manualmente.
- **Verificação de tolerâncias:** classificação dos resultados conforme os limites estabelecidos pelo usuário.
- **Histórico de inspeções:** armazenamento dos resultados em banco de dados SQLite.
- **Exportação de dados:** geração de arquivos CSV e impressão de relatórios pela interface.

## Tecnologias utilizadas

| Tecnologia | Aplicação |
|---|---|
| Python | Linguagem principal e processamento dos dados |
| NumPy | Operações numéricas e manipulação de coordenadas |
| SciPy | Ferramentas de processamento científico |
| Open3D | Leitura e processamento de nuvens de pontos |
| FastAPI | Desenvolvimento da API e comunicação entre backend e frontend |
| Uvicorn | Servidor para execução da aplicação |
| SQLite | Armazenamento do histórico de inspeções |
| HTML, CSS e JavaScript | Interface gráfica e visualização 3D |
| Pytest | Testes automatizados |

---

## Como funciona

O processamento é organizado em etapas:

1. **Importação:** o usuário carrega uma nuvem de pontos e seleciona a unidade de medida do arquivo.
2. **Visualização:** o sistema apresenta a nuvem em um visualizador tridimensional.
3. **Definição das referências:** o usuário informa manualmente a largura e a altura planejadas para o elemento construtivo.
4. **Pré-processamento:** são realizadas etapas de validação e tratamento dos dados para preparar a nuvem para a análise.
5. **Identificação da superfície:** o algoritmo RANSAC procura o plano predominante na nuvem de pontos.
6. **Extração geométrica:** o sistema calcula as dimensões e a orientação da superfície identificada.
7. **Comparação:** os resultados são comparados com as dimensões de referência e as tolerâncias configuradas.
8. **Armazenamento:** quando habilitado, o resultado da inspeção é registrado no banco de dados SQLite.
9. **Exportação:** os dados podem ser exportados em CSV ou impressos pela interface.

### Indicadores analisados

| Indicador | Descrição |
|---|---|
| Largura | Dimensão horizontal estimada do elemento |
| Altura | Dimensão vertical estimada do elemento |
| Desaprumo | Desvio da orientação vertical da parede |

Os desvios dimensionais são calculados a partir da diferença entre o valor medido e o valor de referência. O desaprumo é apresentado como uma medida de inclinação por unidade de altura.

---


### Principais módulos

- `app/main.py`: aplicação FastAPI, endpoints, recebimento de arquivos e integração dos módulos.
- `app/ingest/point_cloud.py`: leitura, validação e conversão das nuvens de pontos para metros.
- `app/geometry/preprocess.py`: operações de pré-processamento e limpeza dos dados.
- `app/geometry/planes.py`: identificação e ajuste de planos utilizando RANSAC.
- `app/geometry/measures.py`: cálculo das dimensões e do desaprumo.
- `app/geometry/deviation.py`: comparação dos resultados com as tolerâncias.
- `app/geometry/analyze.py`: organização do fluxo de análise geométrica.
- `app/geometry/types.py`: estruturas de dados, referências e parâmetros geométricos.
- `app/db/repository.py`: persistência dos resultados, consultas ao histórico e exportação CSV.
- `app/static/`: arquivos responsáveis pela interface gráfica e pelo visualizador tridimensional.
- `tests/`: testes automatizados para processamento geométrico, leitura de arquivos e banco de dados.

---

## Instalação


### 1. Clonar o repositório

```bash
git clone https://github.com/condemilk/proj-nuvem-pontos.git
```

Acessar a pasta do projeto:

```bash
cd proj-nuvem-pontos
```

> Se o diretório do software estiver dentro de uma subpasta, entre nela antes de executar os próximos comandos.

### 2. Criar um ambiente virtual

Linux / macOS:

```bash
python3 -m venv .venv
```

Ativar o ambiente:

```bash
source .venv/bin/activate
```

Windows (PowerShell):

```powershell
python -m venv .venv
.\.venv\Scripts\Activate.ps1
```

### 3. Instalar as dependências

Atualizar o pip:

```bash
python -m pip install --upgrade pip
```

Instalar as bibliotecas:

```bash
pip install -r requirements.txt
```

---

## Executando o software

Com o ambiente virtual ativado e as dependências instaladas, execute o comando na raiz da pasta do projeto:

```bash
uvicorn app.main:app --reload
```

Após iniciar o servidor, acesse:

**Interface do sistema:**

```text
http://127.0.0.1:8000
```

**Documentação interativa da API:**

```text
http://127.0.0.1:8000/docs
```

Para encerrar o servidor, pressione `CTRL + C` no terminal.

O parâmetro `--reload` reinicia automaticamente o servidor quando alterações no código são detectadas. Ele é indicado durante o desenvolvimento.

---

### Parâmetros de análise

| Parâmetro | Valor inicial | Unidade |
|---|---:|---|
| Tolerância dimensional | 10 | mm |
| Tolerância de desaprumo | 5 | mm/m |
| Limiar RANSAC | 10 | mm |

**Importante:** os valores iniciais de tolerância são provisórios. Eles devem ser ajustados de acordo com as especificações do projeto e as normas técnicas aplicáveis.

---

## Formatos de arquivo e unidades

O sistema aceita:

| Formato | Descrição |
|---|---|
| `.XYZ` | Coordenadas tridimensionais em texto |
| `.TXT` | Arquivo de texto contendo coordenadas |
| `.CSV` | Dados separados por vírgulas, ponto e vírgula ou espaços |
| `.PTS` | Arquivo de pontos em formato texto |
| `.PCD` | Point Cloud Data, em formato ASCII ou compatível com Open3D |
| `.PLY` | Polygon File Format, compatível com Open3D |

Para os arquivos de texto, são necessárias pelo menos três colunas numéricas correspondentes às coordenadas X, Y e Z. Quando houver cabeçalho com os nomes `x`, `y` e `z`, o sistema utiliza essas colunas.

As unidades disponíveis na interface são metros, centímetros e milímetros. Internamente, todas as coordenadas são convertidas para **metros**.

O tamanho máximo de arquivo aceito pelo endpoint de upload é de 200 MB.

---

## Premissas e limitações atuais

O BIM Inspect está em desenvolvimento e possui algumas premissas importantes:

- As dimensões de referência são informadas manualmente pelo usuário.
- A versão atual não realiza importação de modelos BIM ou arquivos IFC.
- Não há alinhamento automático da nuvem de pontos com um modelo externo.
- O sistema assume que o eixo Z da nuvem corresponde à vertical real. Portanto, o sensor deve estar nivelado durante a aquisição, ou a nuvem deve ser corrigida previamente.
- Caso o sensor esteja inclinado, o cálculo do desaprumo pode apresentar um erro sistemático.
- O RANSAC identifica o plano predominante, sendo necessário que a nuvem contenha pontos suficientes representando a superfície analisada.
- A análise depende da qualidade, densidade e orientação dos pontos adquiridos.
- Uma nuvem que represente apenas uma linha ou uma superfície incompleta pode não fornecer informações suficientes para calcular todas as dimensões.

**Atenção:** os resultados são estimativas geométricas produzidas a partir dos dados de entrada. A confiabilidade das medições depende da qualidade da aquisição, da calibração do equipamento e da validação dos resultados com referências dimensionais conhecidas.

---

## Banco de dados e histórico

O sistema utiliza SQLite para armazenar os registros das inspeções.

Por padrão, os dados são organizados em:

```text
data/
├── inspecoes.db
└── uploads/
```

- `inspecoes.db`: banco de dados com o histórico e os resultados das inspeções.
- `uploads/`: arquivos de nuvens de pontos enviados ao sistema e seus metadados.

O histórico pode ser exportado pela interface em formato CSV. O sistema também permite configurar outro diretório de armazenamento por meio da variável de ambiente `DATA_DIR`.

Exemplo em Linux/macOS:

```bash
DATA_DIR=/caminho/para/dados uvicorn app.main:app --reload
```

---


## Melhorias futuras

Algumas funcionalidades previstas para a evolução do BIM Inspect incluem:

- Seleção manual de regiões de interesse na nuvem de pontos.
- Aprimoramento dos filtros de remoção de ruídos e pontos discrepantes.
- Redução configurável da quantidade de pontos por Voxel Downsampling.
- Identificação e separação automática de diferentes superfícies.
- Mapa de desvios da superfície com representação por cores.
- Indicadores estatísticos adicionais para avaliação dos erros.
- Indicadores de qualidade e densidade da nuvem de pontos.
- Calibração do sistema de aquisição e correção de erros sistemáticos.
- Relatórios PDF e comparação de inspeções realizadas em diferentes datas.
- Integração futura com modelos BIM/IFC.

---

## Contexto do projeto

O BIM Inspect é um projeto de desenvolvimento de protótipo voltado à aplicação de processamento de nuvens de pontos no monitoramento da qualidade geométrica na construção civil.

A proposta é explorar a integração entre aquisição tridimensional de dados, processamento computacional e análise dimensional para apoiar a comparação entre o estado executado e as referências planejadas de elementos construtivos.

**Repositório:** [github.com/condemilk/proj-nuvem-pontos](https://github.com/condemilk/proj-nuvem-pontos)
