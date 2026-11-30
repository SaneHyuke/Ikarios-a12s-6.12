# RiggsDosson — Galaxy A12s (SM-A127F) / Exynos 850 / Linux 6.12

Port do kernel Linux 6.12.x para o Samsung Galaxy A12s (SM-A127F), SoC Exynos 850 / S5E3830.

## Estado atual

- **Build:** o fluxo de compilação gera `vmlinux`, `Image.gz`, o DTB `exynos850-a127f.dtb` e os módulos. O estado anterior do projeto registrou build concluído com sucesso.
- **Hardware:** **não testado**. Compilar não significa que os dispositivos inicializam ou funcionam no aparelho.
- **Validação desta alteração:** os placeholders foram adicionados sem ativação de hardware; isto não substitui um novo build completo nem teste no aparelho.

> **Segurança:** nenhum pino, endereço I2C, regulador ou compatível específico do A12s pode ser ativado sem referência cruzada de **pelo menos duas fontes independentes e verificáveis**. Enquanto isso não ocorrer, o node deve permanecer `status = "disabled"`. Um GPIO errado pode danificar o aparelho.

## O que está integrado

| Componente | Driver / configuração | DTS | Status | O que falta |
|---|---|---|---|---|
| Base Exynos 850 | `CONFIG_ARCH_EXYNOS`, `CONFIG_SOC_S5E3830` | `exynos850.dtsi` | Integrado; hardware não testado | Validação de boot, memória, clocks e energia |
| Display / painel | drivers de painel e `EXYNOS_DPU30` | painel NT36525B CTC e DOT | Integrado; hardware não testado | Confirmar variante do painel e imagem estável |
| Touch | Synaptics TCM, Ilitek e Novatek | nós SPI; Ilitek/Synaptics desativados | Integrado; hardware não testado | Testar painel efetivamente instalado |
| GPU Mali | `CONFIG_MALI_BIFROST_R38P1=y` | `mali@11500000` | Compila; hardware não testado | Validar DVFS, frequências, memória e userspace |
| DMA heaps | `CONFIG_DMABUF_HEAPS=y`, `CONFIG_DMABUF_HEAPS_SYSTEM=y` | infraestrutura do kernel | Compila; hardware não testado | Testar alocação e interoperabilidade com GPU/câmera |
| eMMC | `MMC_DW_EXYNOS` | `&mmc_0` | Integrado; hardware não testado | Testar inicialização e armazenamento |
| USB | `USB_DWC3`, `USB_DWC3_EXYNOS` | `&usbdrd`, PHY e DWC3 | Integrado; hardware não testado | Validar periférico, host e alimentação |
| UART | driver Samsung | `&serial_0` | Integrado; hardware não testado | Confirmar console e cabos/níveis usados |
| PMIC | S2MPU12 e SM5714 | `&acpm_mfd_bus`, `&i2c_3` | Integrado; hardware não testado | Validar reguladores, carga e bateria |
| Áudio codec | `SND_SOC_SMA1303` | `sma1303@1e` | Integrado; hardware não testado | Validar alto-falante e roteamento de áudio |
| NFC | `NFC_PN547` | `pn547@2b` | Integrado; hardware não testado | Validar IRQ, firmwares e HAL |
| Vibrador | `CONFIG_INPUT_GPIO_VIBRA=y` (`gpio-vibra.o`) | `vibrator-pending` | Driver compila; node desativado | GPIO, polaridade, pinctrl e função de evento |
| Wi-Fi/Bluetooth | ainda não identificado | `wifi-bluetooth-pending` | Desativado | Chip, barramento, driver, firmware e GPIOs |
| Sensores | drivers ainda não identificados | `sensors-pending` | Desativado | Modelos, binding, barramento, endereços, IRQs e alimentação |
| Câmera principal | driver ainda não identificado | `camera-main-pending` | Desativado | Sensor, interface, clocks, reset, supplies e endpoints |
| Ultra-wide / frontal | drivers ainda não identificados | checklist no mesmo DTSI pendente | Desativado | Identificar módulos e repetir verificação por câmera |
| Impressão digital | driver/HAL ainda não identificados | `fingerprint-pending` | Desativado | Sensor, interface, IRQ, reset, driver, binding e HAL |
| Modem | driver ainda não identificado | `modem-pending` | Desativado | Chip, interface, firmware, memória, IRQs e energia |

Os símbolos `*_A127F` comentados em `exynos850_a12s_defconfig` são **checklists**, não símbolos Kconfig existentes. Não os trate como opções até que um driver e um Kconfig reais sejam adicionados.

## Placeholders seguros

Os componentes pendentes ficam isolados em:

- `arch/arm64/boot/dts/exynos/exynos850-a127f-pending.dtsi`
- `arch/arm64/configs/exynos850_a12s_defconfig`

O DTSI é incluído por `exynos850-a127f.dts`. Todos os nodes ativos estão com `status = "disabled"`; o node do vibrador está totalmente comentado porque sua binding exige `enable-gpios`. Os campos comentados documentam o que precisa ser descoberto; **não são propriedades válidas de um device tree final** e não devem ser descomentados com valores estimados.

### Auditoria de 2026-11-30 — Linux 6.12.119

A busca por `exynos850`, `s5e3830` e `exynos3830` confirmou que a árvore não possui os drivers vendor `bcmdhd`, `scsc`, fingerprint Samsung/Goodix ou modem Shannon/Exynos CP. Os símbolos `*_A127F` anteriores eram fictícios e foram removidos do defconfig.

| Subsistema | Suporte real encontrado | Binding / símbolos Kconfig existentes | Decisão |
|---|---|---|---|
| Vibrador | `drivers/input/misc/gpio-vibra.c` | `input/gpio-vibrator.yaml`; `CONFIG_INPUT_GPIO_VIBRA`; compatível `gpio-vibrator`, propriedade `enable-gpios` | Binding corrigida; node comentado e GPIO pendente |
| Wi-Fi/BT | Apenas drivers Broadcom genéricos e Bluetooth HCI; não há `bcmdhd`/`scsc` | `CONFIG_BT`, `CONFIG_BT_HCIUART`, `CONFIG_BT_HCIUART_BCM`; `CONFIG_BRCMSMAC` não equivale ao bcmdhd | Não habilitar driver por semelhança de marca |
| Sensores | Diversos drivers IIO genéricos | Exemplos reais: `CONFIG_BMA400`, `CONFIG_BMC150_ACCEL`, `CONFIG_BMG160`, `CONFIG_VCNL3020`, `CONFIG_SX9310`; cada um exige a binding do sensor correspondente | Nenhum modelo confirmado por duas fontes |
| Câmeras | Host CSI Samsung legado e sensores I2C genéricos | `CONFIG_VIDEO_SAMSUNG_EXYNOS4_IS`, `CONFIG_VIDEO_S5P_MIPI_CSIS`, `CONFIG_VIDEO_S5K6A3`, `CONFIG_VIDEO_OV5647`; bindings em `Documentation/devicetree/bindings/media/` | Controlador/sensores A12s ainda exigem portagem e validação |
| Fingerprint | Nenhum driver upstream encontrado | Nenhum `CONFIG_FINGERPRINT_*` real nesta árvore | Driver e binding precisam ser portados |
| Modem | Core `remoteproc`; nenhum driver Shannon/Exynos CP | `CONFIG_REMOTEPROC`, `CONFIG_REMOTEPROC_CDEV` | Infraestrutura não substitui driver de modem |

Na auditoria inicial, a pesquisa no kernel Android A12s decompilado encontrou indícios de SCSC, sensorhub/LIS2DL12, câmeras S5KGM2/SR846/GC5035, fingerprint Goodix GW36T1 e modem `s318ap`. **Esses achados, isoladamente, não autorizavam ativação.** A validação posterior do DTBO stock está documentada abaixo.

### Cruzamento com MizKernel (2026-11-30)

Foi comparado o commit [`2dfb4352ba2a57950e4e795c6fc4108f269a5759`](https://github.com/MizProject/MizKernel-Galaxy-A12s-Refresh/tree/2dfb4352ba2a57950e4e795c6fc4108f269a5759) de `MizProject/MizKernel-Galaxy-A12s-Refresh` (Linux 4.19.162) com o commit [`5b14c327a4d1872c98bb8429c37c98164052133f`](https://github.com/ProjectDozG/android_kernel_samsung_a12s/tree/5b14c327a4d1872c98bb8429c37c98164052133f) de `ProjectDozG/android_kernel_samsung_a12s`.

- Os DTS de placa não são byte a byte idênticos, mas concordam nos nós relevantes de vibrador, sensorhub, câmeras, fingerprint e modem.
- O header `is-vendor-sensor-pwr_aau_v12s_r01.h` é **idêntico** nas duas árvores: SHA-256 `07fe0c660252d069f397e5beada0ee885ac9c4bcdc6e77d120a4dc35ea261efa`. Ele confirma os sinais de alimentação/reset de S5KGM2, SR846 e GC5035.
- O MizKernel é uma importação achatada do kernel Samsung 4.19, sem histórico que comprove procedência independente. Por isso, a concordância é tratada como **corroboração do mesmo material vendor**, não como segunda fonte independente.
- O vibrador continua sem GPIO confirmado: ambas as árvores usam `samsung,dc_vibrator`, não `gpio-vibrator`.
- Os símbolos vendor encontrados (`SCSC_CORE`, `SCSC_WLAN`, `SENSORS_GW3X`, `EXYNOS_MODEM_IF`, `SEC_MODEM_S5000AP`, `SHM_IPC`, `VIDEO_EXYNOS_PABLO_ISP` e `CAMERA_CIS_*`) não existem no 6.12 e estão apenas documentados no defconfig.
- Os valores correlacionados foram registrados como comentários no DTSI; **naquela etapa nenhum node foi habilitado** enquanto não houvesse binding, driver portado e fonte independente.

O portal Samsung lista seis resultados SM-A127F, incluindo `SM-A127F_13_Opensource.zip`. O ZIP não estava disponível localmente, mas um `dtbo.img` stock foi fornecido em `/home/sanehyuke/Downloads/dtbo.img` e inspecionado.

### Validação com DTBO stock (2026-11-30)

O container DTBO tem SHA-256 `876b7c69e10fc97a25f6718029c85ab11418b95f2b031574420e50e3931778dc` e contém dois overlays. O overlay `dtbo.1` (SHA-256 `77143df31713fd8ac7a9def130dc2379644c1c9bdcaab92c522e74a293f565c2`) foi decompilado e comparado com o DTS do MizKernel.

O nó `gw3x` coincide exatamente em:

- SPI `spi_1`, CS0 e 9.600.000 Hz;
- reset `gpg1-1`, IRQ `gpa0-5` e CS `gpp2-1`, todos active-high;
- barramento `gpp2-0` CLK, `gpp2-2` MISO e `gpp2-3` MOSI;
- alimentação `VDD_BTP_3P3` (LDO26);
- estados pinctrl `gfspi_*` e `spi-fp-*`, incluindo funções, pulls e drive strengths.

Com essa segunda fonte, o node `goodix@0` foi adicionado a `&spi_1` com `status = "okay"`. O probe do driver não lê o sensor nem o reseta; energia e reset continuam sob controle dos ioctls do HAL. O driver **não foi testado em hardware**.

O vibrador foi comparado separadamente: o DTBO stock e o MizKernel usam `samsung,dc_vibrator`, motor `COINDC` e supply `VDD_MOTOR_3P3` (LDO31). Nenhuma das fontes contém GPIO ou pinctrl para o motor. Portanto, o node `gpio-vibrator` permanece comentado/desativado; não há pino confirmado para preencher.

### Viabilidade da portagem dos drivers MizKernel

O MizKernel usa Linux 4.19.162 e uma pilha vendor profundamente dependente de APIs Exynos antigas. A portagem não consiste em copiar diretórios:

| Subsistema | Componentes vendor | Complexidade | Bloqueios principais |
|---|---|---|---|
| Fingerprint GW36T1 | `drivers/fingerprint`, `SENSORS_GW3X`, `fingerprint_common_lsi` | Média | GPIO/pinctrl legado, `class_create`, netlink, TEE e ABI de userspace; não há binding upstream |
| Modem `s318ap` | `drivers/soc/samsung/cpif`, `EXYNOS_MODEM_IF`, `SEC_MODEM_S5000AP`, `SHM_IPC` | Alta | MCU IPC, PMU/CAL/SMC, secure boot, reserved memory e ABI com modem/RIL |
| Wi-Fi/Bluetooth | `drivers/net/wireless/scsc`, `drivers/misc/samsung/scsc`, `scsc_bt`, `SCSC_CORE`, `SCSC_WLAN`, `SCSC_BT` | Muito alta | Firmware Maxwell/BSMHCP, `cfg80211_ops`, netif/qdisc internals e platform glue `platform_mif_3830.c` |
| Câmeras/CSI | `drivers/media/platform/exynos/camera`, `VIDEO_EXYNOS_PABLO_ISP`, `CAMERA_CIS_GM2_OBJ`, `CAMERA_CIS_SR846_OBJ`, `CAMERA_CIS_GC5035_OBJ` | Muito alta | Framework FIMC-IS/Pablo, CSI, DMA/vb2, PHY, setfiles e HAL proprietários |

O BT SCSC não usa o stack Bluetooth mainline (`CONFIG_BT` está desligado no MizKernel), e o modem usa SHMEM, não PCIe. Firmwares Wi-Fi/BT e setfiles de câmera ficam fora do kernel.

### Port do fingerprint GW36T1

O driver Goodix foi portado para o 6.12 em `drivers/fingerprint/` e habilitado como `CONFIG_SENSORS_GW3X=m`. O port implementa o caminho SPI normal (REE), char device, netlink, sysfs, GPIO descriptors, regulador, pinctrl e ioctls do HAL. O caminho TEE e o boost de CPU não foram incluídos.

O node DTS foi validado e habilitado após o cruzamento com o DTBO stock descrito acima. O probe não lê o ID do sensor, não reseta nem energiza o dispositivo; essas operações só ocorrem mediante ioctls do HAL. A compilação do módulo foi validada com `W=1`, mas o driver **não foi testado em hardware**.

A recomendação é validar esse fingerprint isoladamente antes de enfrentar SCSC, CPIF e a pilha de câmera. Cada etapa exige fonte independente de pinagem, binding documentada e teste de compilação antes de qualquer ativação.


Para habilitar um componente:

1. Identifique o chip/modelo e a binding upstream correspondente.
2. Obtenha duas fontes independentes que confirmem cada pino, endereço, polaridade, clock, regulador e IRQ.
3. Mova o node para o barramento/controlador correto, com `compatible` e propriedades aceitas pela binding.
4. Adicione o driver e as opções Kconfig reais.
5. Mantenha `disabled` durante a revisão e nos testes iniciais.
6. Documente fontes, procedimento e resultado antes de mudar para `okay`.

## Fontes confiáveis para os dados pendentes

Nenhuma fonte sozinha é suficiente para ativar pinos. A fonte deve ser específica do **SM-A127F** ou ter correspondência de placa comprovada; não use dados de M12/A13 apenas porque o SoC é parecido.

### 1. Vibrador / haptic

Buscar:

- GPIO e polaridade do motor;
- grupo/linha do controlador GPIO (por exemplo, GPA/GPG, **a confirmar**);
- pinctrl e função de evento/feedback.

Onde buscar:

- **DTBO original do SM-A127F**, extraído da firmware stock compatível com a revisão do aparelho; é a principal fonte de barramento e pinagem.
- **Kernel Android A12s aberto**, preferencialmente a árvore e revisão correspondentes à ROM, para confirmar o driver e as propriedades.
- **Samsung Open Source**: portal oficial `opensource.samsung.com`, procurando o modelo SM-A127F e o pacote de kernel/device tree da build exata. Registre a build e o pacote baixado.
- **Documentação upstream** do driver `gpio-vibra` e sua binding, para validar o formato das propriedades — não para descobrir a pinagem do aparelho.
- **Referência comunitária específica do A12s**, apenas como segunda fonte e depois de confrontar com DTBO/kernel.

### 2. Sensores: proximidade, acelerômetro e giroscópio

Buscar:

- modelo e `compatible` de cada sensor;
- controlador I2C e endereço de 7 bits;
- IRQ: pino GPIO ou interrupção do controlador, tipo e polaridade;
- alimentação, reset, clock e pinctrl;
- se acelerômetro e giroscópio estão no mesmo chip.

Onde buscar:

- DTBO original SM-A127F: nós filhos de `i2c*`, propriedades `reg`, `interrupts`, GPIOs e supplies.
- Kernel Android A12s aberto: driver, binding, tabela de dispositivos e logs de probe.
- Samsung Open Source, usando a build/modelo exatos.
- Binding upstream de cada sensor identificado, para interpretar as propriedades.
- Logs do Android stock obtidos no próprio aparelho (`dmesg`, `logcat` quando acessível), comparados com os nós do DTBO.

### 3. Câmeras principal, ultra-wide e frontal

Buscar, separadamente para cada módulo:

- modelo do sensor e do módulo;
- interface (I2C/CSI), endereço I2C quando aplicável;
- `reset-gpios`, `powerdown-gpios` e polaridade;
- clocks, frequências e `clock-names`;
- reguladores AVDD, DVDD, DOVDD e IOVDD, com tensões;
- CSI port, data-lanes, link-frequencies e endpoints;
- foco automático e flash, se presentes.

Onde buscar:

- DTBO original: nós de câmera, `camera`/`sensor`, endpoints CSI, clocks e supplies.
- Kernel Android A12s aberto: driver do sensor, board file, binding e tabelas de módulos.
- Samsung Open Source, build SM-A127F correspondente.
- ROM/vendor stock: manifestos, arquivos de configuração de câmera e bibliotecas que identificam os sensores.
- Binding upstream do sensor e do controlador CSI identificados.
- Fotos da placa ou documentação pública de reparo **somente como pista**, nunca como prova única de sinal elétrico.

### 4. Wi-Fi / Bluetooth

Buscar:

- chip e interface (SDIO/UART/USB/PCIe, a confirmar);
- driver e `compatible`;
- nome exato do firmware Wi-Fi e Bluetooth;
- `reset-gpios`, `irq-gpios`, wake e clock requests;
- alimentação, reguladores e pinctrl.

Onde buscar:

- DTBO original: nó Wi-Fi/BT, barramento, GPIOs e `firmware-name`/`firmware-path`.
- Kernel Android A12s aberto: driver, headers e arquitetura do chip.
- Partições/vendor da ROM stock: firmwares, manifestos e arquivos de configuração; confira hashes/versão da build.
- Samsung Open Source, build e modelo exatos.
- Documentação do driver/firmware identificado, para naming e formato — sem assumir compatibilidade entre chips.

### 5. Impressão digital

Buscar:

- modelo do sensor;
- interface (SPI/I2C, a confirmar) e endereço/CS;
- IRQ, reset, alimentação e clock;
- driver, binding e HAL usados pela ROM.

Onde buscar:

- DTBO original e kernel Android A12s aberto.
- Samsung Open Source, build SM-A127F correspondente.
- Partições vendor/system da ROM stock: HAL `fingerprint`, serviço, manifesto VINTL, bibliotecas e init `.rc`.
- Binding upstream e documentação do sensor depois da identificação.

A existência de um HAL não prova o modelo do sensor; cruze os dados.

### 6. Modem

Buscar:

- chip/modem e interface com o AP;
- driver, `compatible` e protocolo;
- firmware, memory-region, mailboxes;
- reset, power, wake IRQ e alimentação.

Onde buscar:

- DTBO original e kernel Android A12s aberto.
- Samsung Open Source, build SM-A127F correspondente.
- ROM/vendor stock: firmwares, configuração de rádio e serviços de modem.
- Documentação do modem/controlador identificado.

Não copie nós de modem de outro aparelho Exynos 850 sem comprovar a mesma placa e revisão.

## Build

Requisitos: Linux, Clang/LLD compatível, `make`, `tar` e `gzip`. O script usa `../toolchains/clang/host/linux-x86/clang-r614150` por padrão; é possível sobrescrever `CLANG_DIR`.

```bash
./build_kernel.sh
```

Saídas esperadas:

- `arch/arm64/boot/Image.gz`
- `arch/arm64/boot/dts/exynos/exynos850-a127f.dtb`
- `out/a12s/a12s-modules.tar.gz`

Para validar apenas o device tree após mudanças nos placeholders:

```bash
make ARCH=arm64 LLVM=1 exynos/exynos850-a127f.dtb
```

Isso valida sintestrutura do DTS, **não** a segurança elétrica nem a funcionalidade.

## Como colaborar

Abra uma issue no repositório do projeto com:

- modelo exato (`SM-A127F`) e build/versão da ROM stock;
- componente e dado investigado;
- **duas fontes independentes**, com links, commit/build e caminho do arquivo;
- trecho do DTBO/kernel que comprova o valor;
- binding upstream usada para interpretar a propriedade;
- logs de teste no hardware, quando existirem;
- resultado esperado e riscos identificados.

Não envie dumps proprietários sem verificar a licença. Para propor mudança, mantenha o componente desativado até a revisão das fontes. A discussion/issue é o lugar para evidências; alterações de pinagem exigem também teste controlado no aparelho.

## Aviso final

Este projeto não fornece garantia de boot ou funcionamento. GPIO, alimentação e reset incorretos podem causar curto, aquecimento ou dano permanente. Não use `okay` como forma de “testar”: primeiro confirme as fontes, depois valide em ambiente controlado.
