# NegativeBW

**Português (Brasil)** · [English](README.en.md) · [Español (Latinoamérica)](README.es-419.md)

NegativeBW é um efeito de acessibilidade para o KDE Plasma. Ele inverte em tempo real os pixels sob o ponteiro, preservando o formato do cursor em uso. A mesma seta pode ficar branca sobre uma área preta e preta sobre uma área branca.

![A seta cruza a divisão entre branco e preto e inverte a cor em cada metade.](images/negativebw-demo.png)

## Novidades da versão 0.3.0

- Corrige uma falha do KWin 6.8.3 ao receber feedback de apresentação de aplicativos Wayland nativos. O filtro do cursor usa a camada real da saída e é removido antes do feedback.
- Adiciona a opção **Sempre inverter** para manter o cursor invertido em tela cheia.
- Em sessões isoladas no CachyOS, Spotify e Heroic abriram em Wayland nativo com o efeito desligado e com a correção ligada. Chrome, Brave e Discord também foram testados com a correção. O KWin manteve o PID durante os testes, sem novos coredumps.

## Requisitos

- KDE Plasma no Wayland, KWin 6.8.3 ou posterior e composição OpenGL. O efeito foi testado no CachyOS com KWin 6.8.3.
- Compilador com suporte a C++23, CMake 3.25 ou mais recente, Extra CMake Modules (ECM) e os arquivos de desenvolvimento do KWin, Qt 6 e KDE Frameworks exigidos pelo KWin. Use os arquivos de desenvolvimento da mesma versão do KWin da sua sessão. Uma atualização do KWin pode exigir recompilação.

No CachyOS usado no teste, os cabeçalhos vieram dos pacotes `kwin`, `kconfig` e `kcmutils` e o ECM do pacote `extra-cmake-modules`.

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

Ao atualizar uma instalação já carregada, encerre e volte à sessão do Plasma depois de instalar para carregar a nova versão do módulo.

O CMake instala o efeito e seu módulo de configuração no diretório de plug-ins do Qt 6. A instalação de efeitos pela janela **Baixar novos efeitos** do Plasma é destinada a pacotes de efeitos interpretados. O NegativeBW é um módulo nativo compilado.

## Ativar, desativar e remover

Abra **Configurações do Sistema → Efeitos da área de trabalho**, procure **NegativeBW**, marque a opção e aplique. Se a lista já estava aberta durante a instalação, feche e reabra as Configurações do Sistema.

Para ativar pela linha de comando na sessão gráfica atual e manter a configuração para os próximos logins, use os comandos a seguir.

```bash
kwriteconfig6 --file kwinrc --group Plugins --key contrastcursorEnabled --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects loadEffect s contrastcursor
```

Se a chamada retornar `b false`, confirme se o plug-in foi instalado no diretório do Qt 6 usado pelo KWin e se ele foi compilado para a versão em execução. Se o efeito já estiver carregado, a chamada também pode retornar `b false`.

Para desativar, desmarque a opção em **Efeitos da área de trabalho** e aplique. Para desinstalar, consulte `build/install_manifest.txt` e remova os módulos `contrastcursor.so` e `kwin_contrastcursor_config.so` nos caminhos listados.

## Tela cheia e capturas

- Em **Efeitos da área de trabalho**, clique na engrenagem ao lado de **NegativeBW** e marque **Sempre inverter** para manter a inversão em tela cheia. A opção desativa a apresentação direta (*direct scanout*) nos monitores em que o ponteiro invertido estiver visível.
- Por padrão, o efeito preserva a apresentação direta. Quando o KWin encontra uma cena candidata, o NegativeBW usa o cursor padrão naquele monitor.
- Nas capturas e gravações do KWin, a opção de incluir o ponteiro controla a presença do cursor padrão. A inversão é aplicada à imagem exibida no monitor.
- O efeito usa o cursor padrão quando a saída não oferece uma camada de pintura ou quando o contexto OpenGL não permite desenhar a máscara com segurança.
- A tela de bloqueio usa o cursor padrão.

Também é possível ativar **Sempre inverter** e aplicar a configuração na sessão atual pela linha de comando.

```bash
kwriteconfig6 --file kwinrc --group Effect-contrastcursor --key AlwaysInvert --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects reconfigureEffect s contrastcursor
```

## Licença

[GPL-2.0-or-later](LICENSE).
