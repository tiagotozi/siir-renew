# Referência: código original do siir

Cópias do siir em Python, usadas só para gerar os valores de referência dos testes.
Não fazem parte do firmware.

| Arquivo | Origem |
| --- | --- |
| `calcula_ra.py` | `siir/siir/RedeNeural_Lucas/calcula_ra.py` |
| `neural_network_eto.py` | `siir/siir/RedeNeural_Lucas/neural_network_eto.py` |
| `weights.py` | `siir/siir/RedeNeural_Lucas/weights.py` |
| `manejo_irrigacao.py` | `siir/lucas2/Scripts Tiago/manejo_irrigacao.py` |

Única alteração: em `weights.py`, a lista externa deixou de ser `np.array([...])`
e virou `([...])`. As versões novas do numpy recusam montar um array com matrizes
de tamanhos diferentes. Os valores dos pesos não mudaram.
