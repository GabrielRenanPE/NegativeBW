# NegativeBW

NegativeBW é um efeito de acessibilidade para o KDE Plasma. Ele inverte em tempo real os pixels sob o ponteiro, preservando o formato do cursor em uso. A mesma seta pode ficar branca sobre uma área preta e preta sobre uma área branca.

![A seta cruza a divisão entre branco e preto e inverte a cor em cada metade.](images/negativebw-demo.png)

## Requisitos

- KDE Plasma no Wayland, KWin 6.8.3 ou posterior e composição OpenGL. O efeito foi testado no CachyOS com KWin 6.8.3.
- Compilador com suporte a C++23, CMake 3.25 ou mais recente, Extra CMake Modules (ECM) e os arquivos de desenvolvimento do KWin, Qt 6 e KDE Frameworks exigidos pelo KWin. Use os arquivos de desenvolvimento da mesma versão do KWin da sua sessão. Uma atualização do KWin pode exigir recompilação.

No CachyOS usado no teste, os cabeçalhos vieram do pacote `kwin` e o ECM do pacote `extra-cmake-modules`.

## Baixar e instalar

Baixe o [código-fonte da versão mais recente](https://github.com/GabrielRenanPE/NegativeBW/releases/latest) ou clone o repositório.

```bash
git clone https://github.com/GabrielRenanPE/NegativeBW.git
cd NegativeBW
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DKDE_INSTALL_USE_QT_SYS_PATHS=ON
cmake --build build --parallel
sudo cmake --install build
```

Se você baixou o arquivo compactado, extraia-o, entre na pasta extraída e execute os três comandos `cmake`.

O CMake instala o módulo no diretório de plug-ins do Qt 6. A instalação de efeitos pela janela **Baixar novos efeitos** do Plasma é destinada a pacotes de efeitos interpretados. O NegativeBW é um módulo nativo compilado.

## Ativar, desativar e remover

Abra **Configurações do Sistema → Efeitos da área de trabalho**, procure **NegativeBW**, marque a opção e aplique. Se a lista já estava aberta durante a instalação, feche e reabra as Configurações do Sistema.

Para ativar pela linha de comando na sessão gráfica atual e manter a configuração para os próximos logins, use os comandos a seguir.

```bash
kwriteconfig6 --file kwinrc --group Plugins --key contrastcursorEnabled --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects loadEffect s contrastcursor
```

Se a chamada retornar `b false`, confirme se o plug-in foi instalado no diretório do Qt 6 usado pelo KWin e se ele foi compilado para a versão em execução. Se o efeito já estiver carregado, a chamada também pode retornar `b false`.

Para desativar, desmarque a opção em **Efeitos da área de trabalho** e aplique. Para remover o plug-in após desativá-lo, consulte `build/install_manifest.txt` e remova o arquivo `contrastcursor.so` no caminho listado.

## Tela cheia e capturas

- Quando o KWin encontra uma cena candidata à apresentação direta (direct scanout), o NegativeBW usa o cursor padrão naquele monitor. A decisão final continua com o KWin e o driver. Nos demais monitores, a inversão ocorre normalmente sobre o conteúdo composto.
- Nas capturas e gravações do KWin, a opção de incluir o ponteiro controla a presença do cursor padrão. A inversão é aplicada à imagem exibida no monitor.
- A tela de bloqueio usa o cursor padrão.

## Licença

[GPL-2.0-or-later](LICENSE).
