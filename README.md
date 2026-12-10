# NegativeBW

**Português (Brasil)** · [English](README.en.md) · [Español](README.es-419.md)

NegativeBW é um efeito de acessibilidade para o KDE Plasma. Ele inverte em tempo real os pixels sob o ponteiro, preservando o formato do cursor em uso. A mesma seta pode ficar branca sobre uma área preta e preta sobre uma área branca.

A inversão acompanha a seta ampliada quando você sacode o ponteiro e o Plasma ativa o efeito **Shake Cursor**.

![A seta cruza a divisão entre branco e preto e inverte a cor em cada metade.](images/negativebw-demo.png)

## Novidades da versão 0.3.0

- Corrige uma falha do KWin 6.8.3 ao receber feedback de apresentação de aplicativos Wayland nativos. O filtro do cursor usa a camada real da saída e é removido antes do feedback.
- Adiciona a opção **Sempre inverter** para manter o cursor invertido em tela cheia.
- Em sessões isoladas no CachyOS, Spotify e Heroic abriram em Wayland nativo com o efeito desligado e com a correção ligada. Chrome, Brave e Discord também foram testados com a correção. O KWin manteve o PID durante os testes, sem novos coredumps.

## Requisitos

- KDE Plasma no Wayland, KWin 6.8.3 ou posterior e composição OpenGL. O efeito foi testado no CachyOS com KWin 6.8.3 e 6.8.4.
- Compilador com suporte a C++23, CMake 3.25 ou mais recente, Extra CMake Modules (ECM) e os arquivos de desenvolvimento do KWin, Qt 6 e KDE Frameworks exigidos pelo KWin. Use os arquivos de desenvolvimento da mesma versão do KWin da sua sessão. Recompile o efeito sempre que a versão do KWin mudar, inclusive em atualizações de correção.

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

### Instalação para seu usuário

Execute `./rebuild.sh` na pasta do projeto. O script compila o efeito e seu módulo de configuração e instala os dois em `${XDG_DATA_HOME:-$HOME/.local/share}/negativebw/plugins`, sem precisar de `sudo`. Você pode passar opções do CMake ao script, como `-DECM_DIR=/caminho/para/ECM/cmake`.

Na primeira instalação, crie o arquivo `plasma-workspace/env/negativebw.sh` em `${XDG_CONFIG_HOME:-$HOME/.config}` com este conteúdo. Saia e entre na sessão do Plasma para aplicar a configuração.

```sh
#!/bin/sh
export QT_PLUGIN_PATH="${XDG_DATA_HOME:-$HOME/.local/share}/negativebw/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
```

### Depois de atualizar o KWin

Para a instalação por usuário, execute novamente `./rebuild.sh`. Para a instalação do sistema, acrescente `--fresh` ao primeiro comando CMake e repita os passos de compilação e instalação. O CMake informa a versão do KWin usada na compilação. Se o módulo ainda estiver carregado ou o processo do KWin ainda for da versão antiga, saia e entre novamente no Plasma.

## Ativar, desativar e remover

Abra **Configurações do Sistema → Efeitos da área de trabalho**, procure **NegativeBW**, marque a opção e aplique. Se a lista já estava aberta durante a instalação, feche e reabra as Configurações do Sistema.

Para ativar pela linha de comando na sessão gráfica atual e manter a configuração para os próximos logins, use os comandos a seguir.

```bash
kwriteconfig6 --file kwinrc --group Plugins --key contrastcursorEnabled --type bool true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects loadEffect s contrastcursor
```

Se a chamada retornar `b false`, confirme se o plug-in foi instalado no diretório do Qt 6 usado pelo KWin e se ele foi compilado para a versão em execução. Se o efeito já estiver carregado, a chamada também pode retornar `b false`.

O comando `journalctl --user -b -u plasma-kwin_wayland.service -g contrastcursor` mostra mensagens do efeito em sessões do Plasma iniciadas pelo systemd, incluindo a versão esperada quando o KWin recusa um módulo incompatível.

Para desativar, desmarque a opção em **Efeitos da área de trabalho** e aplique. Para remover uma instalação do sistema, consulte `build/install_manifest.txt` e remova os módulos `contrastcursor.so` e `kwin_contrastcursor_config.so` nos caminhos listados. Para remover uma instalação por usuário, apague a pasta `negativebw` e o arquivo `negativebw.sh` criados na instalação.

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
