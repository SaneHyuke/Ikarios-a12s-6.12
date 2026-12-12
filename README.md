# IKARIOS-A12s — Galaxy A12s (SM-A127F) / Exynos 850 / Linux 6.12

Port do kernel Linux 6.12.x para o Samsung Galaxy A12s (SM-A127F), SoC Exynos 850 / S5E3830.

## Estado atual

- **Build:** o fluxo de compilação gera `vmlinux`, `Image.gz`, o DTB `exynos850-a12s.dtb` e os módulos. O estado anterior do projeto registrou build concluído com sucesso.
- **Hardware:** **não testado**. Compilar não significa que os dispositivos inicializam ou funcionam no aparelho.
- **Drivers vendor portados:** impressão digital Goodix GW36T1, vibrador DC (`dc_vibrator`/`sec_vibrator`) e modem CPIF (`s318ap`/shmem). Nenhum foi validado em hardware.
- **Validação desta revisão:** as portagens foram verificadas apenas por compilação (`W=1` onde aplicável) e pela checagem do DTB decompilado; isto não substitui teste no aparelho.

> **Segurança:** nenhum pino, endereço I2C, regulador ou compatível específico do A12s pode ser ativado sem referência cruzada de **pelo menos duas fontes independentes e verificáveis**. Onde não há driver portado e binding confirmada, o node permanece `status = "disabled"`. Um GPIO errado pode danificar o aparelho.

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
| Vibrador | `CONFIG_DC_VIBRATOR=y`, `CONFIG_SEC_VIBRATOR=y` (`drivers/vibrator`) | `vibrator` (`samsung,dc_vibrator`, LDO31) | Driver portado; node `okay`; hardware não testado | Testar motor COINDC, tensão e timeout |
| Impressão digital | `CONFIG_SENSORS_GW3X=m` (`drivers/fingerprint`) | `goodix@0` em `&spi_1` | Driver portado; node `okay`; hardware não testado | Validar SPI, IRQ, reset e HAL |
| Modem | `drivers/soc/samsung/cpif`; `CONFIG_EXYNOS_MODEM_IF`, `CONFIG_SEC_MODEM_S5000AP`, `CONFIG_LINK_DEVICE_SHMEM` | `modem-pending` (`samsung,exynos-cp`) e `cp_shmem` | Driver portado; nodes `disabled` | Tabelas IPC, firmware CP e habilitar nodes |
| Wi-Fi/Bluetooth | SCSC vendor (não portado) | `wifi-bluetooth-pending` | Identificado (SCSC integrado ao SoC); desativado | Portar SCSC_CORE/WLAN/BT, nó `scsc_wifibt` e firmware |
| Sensores | A96T3X6/SX9364 portados; LIS2DLC12 pendente (sensorhub) | overlays DTBO stock r00/r01 | Drivers compilam; hardware não testado | Validar grip/SAR no aparelho; firmware SHUB no /lib/firmware (da imagem stock) p/ acelerômetro; nó DT já na dtsi |
| Câmera | GM2/SR846/GC02M1/GC5035 (framework fimc-is, não portado) | `camera-main-pending` | Identificado; desativado | Portar fimc-is/CIS e endpoints CSI |

Os símbolos `*_A127F` comentados em `exynos850_a12s_defconfig` são **checklists**, não símbolos Kconfig existentes. Não os trate como opções até que um driver e um Kconfig reais sejam adicionados.

## Placeholders e drivers portados

Os componentes pendentes e os ports ficam isolados em:

- `arch/arm64/boot/dts/exynos/exynos850-a12s-pending.dtsi`
- `arch/arm64/configs/exynos850_a12s_defconfig`

O DTSI é incluído por `exynos850-a12s.dts`. Os nodes **ainda desativados** (`wifi-bluetooth-pending`, `sensors-pending`, `camera-main-pending`, `modem-pending`, `cp_shmem`) permanecem com `status = "disabled"` e os campos comentados são apenas checklist — **não são propriedades válidas de um device tree final** e não devem ser descomentados com valores estimados. Os nodes do vibrador (`samsung,dc_vibrator`) e do fingerprint (`goodix@0`) já estão com `status = "okay"` após a validação cruzada descrita abaixo.

### Auditoria de 2026-11-30 — Linux 6.12.119

A busca por `exynos850`, `s5e3830` e `exynos3830` confirmou que a árvore não possui, por padrão, os drivers vendor `bcmdhd`, `scsc`, fingerprint Samsung/Goodix ou modem Shannon/Exynos CP. Os símbolos `*_A127F` anteriores eram fictícios e foram removidos do defconfig.

| Subsistema | Suporte upstream encontrado | Binding / símbolos Kconfig existentes | Decisão |
|---|---|---|---|
| Vibrador | `drivers/input/misc/gpio-vibra.c` (não aplicável) | `input/gpio-vibrator.yaml`; `CONFIG_INPUT_GPIO_VIBRA` | O A12s não tem GPIO de motor confirmado; migrado para o vendor `samsung,dc_vibrator` (ver abaixo) |
| Wi-Fi/BT | Apenas drivers Broadcom genéricos e Bluetooth HCI; não há `bcmdhd`/`scsc` | `CONFIG_BT`, `CONFIG_BT_HCIUART`, `CONFIG_BT_HCIUART_BCM` | Wi-Fi/BT é SCSC integrado ao SoC; driver precisa ser portado |
| Sensores | Diversos drivers IIO genéricos | `SENSORS_A96T3X6[_SUB]`, `SENSORS_SX9364[_SUB]` em `drivers/sensors/` | Grip/SAR portados e compilando; LIS2DLC12 aguarda sensorhub |
| Câmeras | Host CSI Samsung legado e sensores I2C genéricos | `CONFIG_VIDEO_SAMSUNG_EXYNOS4_IS`, `CONFIG_VIDEO_S5P_MIPI_CSIS`, `CONFIG_VIDEO_S5K6A3`, `CONFIG_VIDEO_OV5647` | Controlador/sensores A12s são fimc-is vendor; exigem portagem |
| Fingerprint | Nenhum driver upstream encontrado | Nenhum `CONFIG_FINGERPRINT_*` real nesta árvore | Driver Goodix GW36T1 portado (ver abaixo) |
| Modem | Core `remoteproc`; nenhum driver Shannon/Exynos CP | `CONFIG_REMOTEPROC`, `CONFIG_REMOTEPROC_CDEV` | Infraestrutura não substitui driver de modem; CPIF portado (ver abaixo) |

Na auditoria inicial, a pesquisa no kernel Android A12s decompilado encontrou indícios de SCSC, sensorhub/LIS2DL12, câmeras S5KGM2/SR846/GC5035, fingerprint Goodix GW36T1 e modem `s318ap`. **Esses achados, isoladamente, não autorizavam ativação.** A validação posterior do DTBO stock e da referência 5.10 está documentada abaixo.

### Cruzamento com referências vendor 4.19 (2026-11-30)

Foram comparadas duas importações achatadas do kernel Samsung 4.19 do A12s (commits `2dfb4352ba2a57950e4e795c6fc4108f269a5759` e `5b14c327a4d1872c98bb8429c37c98164052133f`).

- Os DTS de placa não são byte a byte idênticos, mas concordam nos nós relevantes de vibrador, sensorhub, câmeras, fingerprint e modem.
- O header `is-vendor-sensor-pwr_aau_v12s_r01.h` é **idêntico** nas duas árvores: SHA-256 `07fe0c660252d069f397e5beada0ee885ac9c4bcdc6e77d120a4dc35ea261efa`. Ele confirma os sinais de alimentação/reset de S5KGM2, SR846 e GC5035.
- Ambas são importações achatadas do kernel Samsung 4.19, sem histórico que comprove procedência independente. Por isso, a concordância é tratada como **corroboração do mesmo material vendor**, não como segunda fonte independente.
- O vibrador continua sem GPIO confirmado: ambas as árvores usam `samsung,dc_vibrator`, não `gpio-vibrator`.
- Os símbolos vendor encontrados (`SCSC_CORE`, `SCSC_WLAN`, `SENSORS_GW3X`, `EXYNOS_MODEM_IF`, `SEC_MODEM_S5000AP`, `SHM_IPC`, `VIDEO_EXYNOS_PABLO_ISP` e `CAMERA_CIS_*`) não existem no 6.12 e estão apenas documentados no defconfig.
- Os valores correlacionados foram registrados como comentários no DTSI; **naquela etapa nenhum node foi habilitado** enquanto não houvesse binding, driver portado e fonte independente.

O portal Samsung lista seis resultados SM-A127F, incluindo `SM-A127F_13_Opensource.zip`. O ZIP não estava disponível localmente, mas um `dtbo.img` stock foi fornecido em `/home/sanehyuke/Downloads/dtbo.img` e inspecionado.

### Validação com DTBO stock (2026-11-30)

O container DTBO tem SHA-256 `876b7c69e10fc97a25f6718029c85ab11418b95f2b031574420e50e3931778dc` e contém dois overlays. O overlay `dtbo.1` (SHA-256 `77143df31713fd8ac7a9def130dc2379644c1c9bdcaab92c522e74a293f565c2`) foi decompilado e comparado com o DTS das árvores vendor 4.19.

O nó `gw3x` coincide exatamente em:

- SPI `spi_1`, CS0 e 9.600.000 Hz;
- reset `gpg1-1`, IRQ `gpa0-5` e CS `gpp2-1`, todos active-high;
- barramento `gpp2-0` CLK, `gpp2-2` MISO e `gpp2-3` MOSI;
- alimentação `VDD_BTP_3P3` (LDO26);
- estados pinctrl `gfspi_*` e `spi-fp-*`, incluindo funções, pulls e drive strengths.

Com essa segunda fonte, o node `goodix@0` foi adicionado a `&spi_1` com `status = "okay"`. O probe do driver não lê o sensor nem o reseta; energia e reset continuam sob controle dos ioctls do HAL. O driver **não foi testado em hardware**.

O vibrador foi comparado separadamente: o DTBO stock e as árvores vendor usam `samsung,dc_vibrator`, motor `COINDC` e supply `VDD_MOTOR_3P3` (LDO31). Nenhuma das fontes contém GPIO ou pinctrl para o motor, o que descarta o caminho `gpio-vibrator`.

### Referência exynos850-5.10 (2026-12-03)

Foi adicionada como referência principal a árvore `android_kernel_samsung_exynos850-5.10` (**Linux 5.10.276**), muito mais próxima do nosso 6.12 do que as referências 4.19.

- Os DTS de placa `arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r00.dts` e `_r01.dts` são a **fonte legível exata dos dois overlays do DTBO stock** (rev 0 e rev 1–32). O diff contra o `dtbo_entry*.dts` decompilado diverge apenas em separadores multi-string (`, ` vs `\0`). Isso substitui a necessidade de reengenharia do `dtbo.img`.
- O defconfig `arch/arm64/configs/exynos850-a12snsxx_defconfig` fornece o **conjunto definitivo de drivers** do A12s: `DC_VIBRATOR`/`SEC_VIBRATOR`, `SCSC_CORE`/`SCSC_WLAN`/`SCSC_BT` (plataforma `nacho_s620_erd`), `SENSORS_A96T3X6`/`SENSORS_SX9364`/`SENSORS_GW3X`, `EXYNOS_MODEM_IF`/`SEC_MODEM_S5000AP` e as câmeras `CIS_GM2`/`CIS_SR846`/`CIS_GC02M1`/`CIS_GC5035`.
- A árvore inclui o driver `drivers/soc/samsung/cpif` completo (66 entradas) e o driver de vibrador vendor.

Esta árvore é tratada como **corroboração vendor**, não como fonte independente: ela deriva do mesmo kernel Samsung. Porém, por ser a mesma geração 5.10 e trazer os DTS de placa legíveis, é a referência primária para portagem e conferência de pinagem.

### Viabilidade da portagem dos drivers vendor

Os kernels de referência usam Linux 4.19/5.10 e uma pilha vendor dependente de APIs Exynos antigas. A portagem não consiste em copiar diretórios:

| Subsistema | Componentes vendor | Complexidade | Estado no 6.12 |
|---|---|---|---|
| Vibrador DC | `drivers/vibrator/dc`, `drivers/vibrator/common`, `DC_VIBRATOR`/`SEC_VIBRATOR` | Média | **Portado** (ver abaixo) |
| Fingerprint GW36T1 | `drivers/fingerprint`, `SENSORS_GW3X` | Média | **Portado** (ver abaixo) |
| Modem `s318ap` | `drivers/soc/samsung/cpif`, `EXYNOS_MODEM_IF`, `SEC_MODEM_S5000AP`, `SHM_IPC` | Alta | **Driver portado**; nodes desativados (ver abaixo) |
| Wi-Fi/Bluetooth | `drivers/net/wireless/scsc`, `drivers/misc/samsung/scsc`, `scsc_bt`, `SCSC_CORE`/`SCSC_WLAN`/`SCSC_BT` | Muito alta | Identificado; driver ainda não portado |
| Câmeras/CSI | `drivers/media/platform/exynos/camera`, `VIDEO_EXYNOS_PABLO_ISP`, `CAMERA_CIS_*` | Muito alta | Identificado; driver ainda não portado |

O BT SCSC não usa o stack Bluetooth mainline (`CONFIG_BT` está desligado no vendor), e o modem usa SHMEM, não PCIe. Firmwares Wi-Fi/BT e setfiles de câmera ficam fora do kernel.

### Port do vibrador DC

O driver vendor do vibrador DC (`dc_vibrator`, motor COINDC) e a camada core `sec_vibrator` foram portados para o 6.12:

- Código em `drivers/vibrator/dc/` (`dc_vibrator.c`/`.h`, `Kconfig`, `Makefile`) e `drivers/vibrator/common/` (`sec_vibrator.c`, `Kconfig`, `Makefile`); header em `include/linux/vibrator/sec_vibrator.h`.
- Integração em `drivers/Kconfig` e `drivers/Makefile`; defconfig com `CONFIG_SEC_VIBRATOR=y` e `CONFIG_DC_VIBRATOR=y` (e `CONFIG_INPUT_REGULATOR_HAPTIC` desligado).
- Adaptações de API para o 6.12: `class_create()` sem o argumento `owner`; `platform_driver.remove` retorna `void`; inclusão de `<linux/hrtimer.h>` e `<linux/mutex.h>` no header.
- Node DTS `vibrator` (`compatible = "samsung,dc_vibrator"`, `dc_vib,motor_type = "COINDC"`, `dc_vib-supply = <&vdd_motor_3p3>`) com `status = "okay"`.

A compilação dos objetos foi validada e o DTB decompilado confirma `dc_vib-supply` apontando para LDO31 (`VDD_MOTOR_3P3`). O driver **não foi testado em hardware**.

### Port do fingerprint GW36T1

O driver Goodix foi portado para o 6.12 em `drivers/fingerprint/` e habilitado como `CONFIG_SENSORS_GW3X=m`. O port implementa o caminho SPI normal (REE), char device, netlink, sysfs, GPIO descriptors, regulador, pinctrl e ioctls do HAL. O caminho TEE e o boost de CPU não foram incluídos.

O node DTS foi validado e habilitado após o cruzamento com o DTBO stock descrito acima. O probe não lê o ID do sensor, não reseta nem energiza o dispositivo; essas operações só ocorrem mediante ioctls do HAL. A compilação do módulo foi validada com `W=1`, mas o driver **não foi testado em hardware**.

### Port do modem CPIF

O driver CPIF (`soc/samsung/cpif`) foi integrado ao 6.12 como um superset do vendor e compila limpo. As opções de modem foram habilitadas no defconfig: `CONFIG_EXYNOS_MODEM_IF`, `CONFIG_SEC_MODEM_S5000AP`, `CONFIG_MCU_IPC`, `CONFIG_SHM_IPC`, `CONFIG_LINK_DEVICE_SHMEM`, `CONFIG_CP_SECURE_BOOT` e `CONFIG_MODEM_IF_QOS`.

Os nodes DTS (`modem-pending` com `samsung,exynos-cp` e `cp_shmem`) permanecem `status = "disabled"` até que todas as tabelas IPC e uma firmware CP compatível estejam disponíveis.

**Cross-check do link (SBD vs SHMEM):** o DT stock usa `mif,link_name = "shmem"` e `SEC_MODEM_S5000AP` seleciona `LINK_DEVICE_SHMEM`. No 6.12 o SBD link (`link_device_memory_sbd.o`) é compilado dentro do bloco `LINK_DEVICE_SHMEM`, e `CONFIG_LINK_DEVICE_WITH_SBD_ARCH` não é referenciado por nenhum código-fonte (Kconfig órfão). O caminho correto para o nosso tree é `LINK_DEVICE_SHMEM`, mantendo `LINK_DEVICE_WITH_SBD_ARCH` desligado.

### Port dos sensores de grip/SAR

Os quatro drivers de grip/SAR foram portados para o 6.12 em `drivers/sensors/` e compilam:

- `a96t3x6.c`/`a96t3x6_sub.c` (ABOV A96T3X6, revisão r00) e `sx9360.c`/`sx9360_sub.c` (Semtech SX9360/SX9364, revisão r01), com `sensor_core.c` (classe `sensors`, symlinks de input, `sensordump_notifier`) e stubs `include/linux/sec_class.h`/`sensor_core.h`.
- Defconfig: `CONFIG_SENSORS=y`, `CONFIG_SENSORS_A96T3X6[_SUB]=y`, `CONFIG_SENSOR_A96T3X6_LDO_SHARE=y`, `CONFIG_SENSORS_A96T3X6_CRC_CHECK=y`, `CONFIG_SENSORS_SX9364[_SUB]=y`.
- Adaptações de API para o 6.12: `class_create()` sem `owner`; `i2c_driver.probe` de argumento único e `remove` retornando `void`; `of_get_named_gpio_flags` substituído por `of_get_named_gpio` (flags não eram usados); `<asm/unaligned.h>` substituído por `<linux/unaligned.h>`; `sensors_register()` ajustado para a assinatura `struct device *` usada pelos drivers.
- Os nós já existem nos overlays DTBO stock com os mesmos compatibles (`a96t3x6`, `a96t3x6_sub`, `sx9360`, `sx9360_sub`): r00 usa i2c-gpio (`gpp1-2/3` como GPIO, IRQs `gpa0-1`/`gpa4-1`); r01 usa `i2c_4` (SX9360, IRQ `gpa1-6`) e `i2c_5` (SUB, IRQ `gpa0-1`). Os dois conjuntos dividem `gpp1-2/3` e são mutuamente exclusivos por revisão de placa — nunca ativar ambos no mesmo DTB.
- O hook de notificação PDIC/CCIC do grip ficou desativado (`CONFIG_PDIC_NOTIFIER` não existe no 6.12); o driver compila sem ele. O acelerômetro LIS2DLC12 continua pendente: depende do sensorhub (core nanohub portado; faltam nó DT CHUB, firmware SHUB e validação — ver "Port nanohub + cal-if/ECT" abaixo).

Os drivers **não foram testados em hardware**.

### Port nanohub (core CHUB) + cal-if/ECT/ACPM_DVFS

A base para o sensorhub foi portada e compila (build completo validado pelo workflow `Build A12s Kernel`):

- `drivers/staging/nanohub/` (CHUB): core (`chub*.c`, `ipc_*.c`) + driver HAL `main.c`/`comms.c` (`CONFIG_NANOHUB=y`, `CONFIG_NANOHUB_MAILBOX=y`, `CONFIG_SENSOR_DRV=y`). Adaptações para o 6.12: `class_create()` sem `owner` em `main.c`; `current->state` → `current->__state`.
- `drivers/soc/samsung/cal-if/` + `ect_parser/`: `CONFIG_CAL_IF=y`, `CONFIG_CMUCAL=y`, `CONFIG_PMUCAL=y`, `CONFIG_SHUB_PMUCAL=y`, `CONFIG_ACPM_DVFS=y` (Kconfig portado da referência 5.10), `CONFIG_CMUCAL_DEBUG=y` e `CONFIG_CMUCAL_QCH_IGNORE_SUPPORT=y` (exigidos pelos headers/tabelas s5e3830), `CONFIG_ECT=y`.
- `get_fvmap_base()` implementado de verdade: no 5.10 o endereço vinha do driver ACPM vendor (inexistente no 6.12); aqui deriva de `acpm_ipc_get_sram()` + propriedade `fvmap-offset` do nó `samsung,exynos-acpm-dvfs` — mesmo método do `acpm_dvfs.c` upstream. `cal_if_probe()` retorna `-EPROBE_DEFER` se o SRAM ainda não estiver disponível.
- `cal-if/acpm_dvfs.c`: `acpm_ipc_send_data_lazy()` → `acpm_ipc_send_data()` (API do 6.12); removido o platform driver vendor `samsung,exynos-acpm-dvfs` (notificações MIF/PM QoS), porque no 6.12 esse nó pertence ao driver upstream `drivers/soc/samsung/acpm/acpm_dvfs.c` e `acpm_ipc_request_channel()` não aceita RX callbacks (`-EOPNOTSUPP`); `pr_auto()` (sec_debug) → `pr_info()`/`pr_err()`. Em `pmucal_local.c`, o hook `secdbg_exin_set_epd()` foi removido (subsistema `sec_debug` não portado); o erro continua logado via `pr_err()`/`dump_stack()`.
- DTS (`exynos850.dtsi`, valores de `s5e3830.dts` da referência 5.10): nó `cal_if` (`samsung,exynos_cal_if`, reg `0x120e0000 0x8000` = cmu_top, `acpm-ipc-channel = <0x00>`), nó `exynos-ect` e `ect_binary` em `reserved-memory` (`0x90000000`, `0x4b000`).

Nó DT do sensorhub adicionado à `exynos850.dtsi` (`contexthub_0: contexthub`, valores de `s5e3830.dts` da referência 5.10; o label é exigido pelos `__fixups__` dos DTBOs stock r00/r01, que adicionam `sensor-vdd-regulator`, `os-type` e `acc-*` por revisão de placa; clock vendor `DOUT_CLK_CHUB_BUS` id 114 mapeado para `CLK_DOUT_CLKCMU_CHUB_BUS` nos dt-bindings upstream). **Bloqueio restante, externo a esta árvore:** o arquivo de firmware pedido via `request_firmware()` (`os.checked.bin`; os overlays stock indicam `sensorhub/shub_nacho_a12s.bin`) não está em nenhuma árvore de referência local — precisa ser extraído da imagem stock do SM-A127F (ramdisk/vendor) e colocado em `/lib/firmware/`. Sem ele, o download do SHUB falha de forma limpa no probe. Nada disto foi testado em hardware.

A ordem recomendada é validar o fingerprint e o vibrador isoladamente antes de enfrentar SCSC, CPIF e a pilha de câmera. Cada etapa exige fonte independente de pinagem, binding documentada e teste de compilação antes de qualquer ativação.

Para habilitar um componente ainda pendente:

1. Identifique o chip/modelo e a binding upstream correspondente.
2. Obtenha duas fontes independentes que confirmem cada pino, endereço, polaridade, clock, regulador e IRQ.
3. Mova o node para o barramento/controlador correto, com `compatible` e propriedades aceitas pela binding.
4. Adicione o driver e as opções Kconfig reais.
5. Mantenha `disabled` durante a revisão e nos testes iniciais.
6. Documente fontes, procedimento e resultado antes de mudar para `okay`.

## Fontes confiáveis para os dados pendentes

Nenhuma fonte sozinha é suficiente para ativar pinos. A fonte deve ser específica do **SM-A127F** ou ter correspondência de placa comprovada; não use dados de M12/A13 apenas porque o SoC é parecido.

### 1. Vibrador / haptic — resolvido

O A12s **não** usa `gpio-vibrator`: o motor COINDC é alimentado por `VDD_MOTOR_3P3` (LDO31) e controlado pelo vendor `samsung,dc_vibrator`, sem GPIO dedicado (`dc_vib,gpio_en` ausente no stock). O driver foi portado e o node está `okay`. Falta apenas validação em hardware.

Onde buscar (mantido para confirmação):

- **DTBO original do SM-A127F** e os DTS de placa `a12s_eur_open_w00_r00.dts`/`_r01.dts` da referência 5.10.
- **Samsung Open Source**: portal oficial `opensource.samsung.com`, modelo SM-A127F e a build exata.
- **Documentação upstream** do driver equivalente, apenas para validar o formato das propriedades.

### 2. Sensores: acelerômetro e giroscópio

**Grip/SAR resolvido em driver:** A96T3X6 (`SENSORS_A96T3X6[_SUB]`, placa r00) e SX9364 (`SENSORS_SX9364[_SUB]`, placa r01) foram portados para `drivers/sensors/` e compilam. Os nós estão nos overlays DTBO stock com os mesmos compatibles; resta validação em hardware. Detalhes na seção "Port dos sensores de grip/SAR".

Pendente: LIS2DLC12 (acelerômetro via sensorhub, `shub_nacho_a12s.bin`, `acc-lis2dlc12-position = 0x0c`, supply `VDD_SENSOR_1P8`). O core do sensorhub (`drivers/staging/nanohub/`, CHUB) e o driver HAL (`main.c`/`comms.c`, `CONFIG_SENSOR_DRV=y`) foram portados e compilam, mas o nó DT `contexthub_0` já está na `exynos850.dtsi`; faltam o arquivo de firmware do SHUB no `/lib/firmware` (extraído da imagem stock) e a validação em hardware; o driver `drivers/iio/accel/st_lis2dlc` upstream existe, mas o caminho do A12s passa pelo firmware do hub, não por I2C direto. Detalhes na seção "Port nanohub + cal-if/ECT".

Buscar (por sensor):

- modelo e `compatible`;
- controlador I2C e endereço de 7 bits;
- IRQ: pino GPIO ou interrupção do controlador, tipo e polaridade;
- alimentação, reset, clock e pinctrl;
- se acelerômetro e giroscópio estão no mesmo chip.

Onde buscar:

- DTS de placa da referência 5.10 e DTBO original SM-A127F: nós filhos de `i2c*`, `reg`, `interrupts`, GPIOs e supplies.
- Kernel Android A12s aberto: driver, binding, tabela de dispositivos e logs de probe.
- Samsung Open Source, usando a build/modelo exatos.
- Binding upstream de cada sensor identificado, para interpretar as propriedades.
- Logs do Android stock (`dmesg`, `logcat`) comparados com os nós do DTBO.

### 3. Câmeras principal, ultra-wide e frontal

Módulos identificados: S5KGM2 (principal), GC5035, GC02M1, GC02M1 macro, 4HA, SR846 (frontal), atuador FP5529 e flash SM5714, sob o framework fimc-is vendor.

Buscar, separadamente para cada módulo:

- modelo do sensor e do módulo;
- interface (I2C/CSI), endereço I2C quando aplicável;
- `reset-gpios`, `powerdown-gpios` e polaridade;
- clocks, frequências e `clock-names`;
- reguladores AVDD, DVDD, DOVDD e IOVDD, com tensões;
- CSI port, data-lanes, link-frequencies e endpoints;
- foco automático e flash, se presentes.

Onde buscar:

- DTS de placa da referência 5.10 e DTBO original: nós de câmera, endpoints CSI, clocks e supplies.
- Kernel Android A12s aberto: driver do sensor, board file, binding e tabelas de módulos.
- Samsung Open Source, build SM-A127F correspondente.
- ROM/vendor stock: manifestos, arquivos de configuração de câmera e bibliotecas que identificam os sensores.
- Binding upstream do sensor e do controlador CSI identificados.
- Fotos da placa ou documentação pública de reparo **somente como pista**, nunca como prova única de sinal elétrico.

### 4. Wi-Fi / Bluetooth

Identificado: controlador **SCSC integrado ao SoC** (`scsc_wifibt@119C0000`, `compatible = "samsung,scsc_wifibt"`, IRQs MBOX/ALIVE/CFG_REQ/WDOG e syscons `wlbt_remap`/`boot_cfg`), plataforma `nacho_s620_erd`; os pinos `sd2_*` (`gpf2-0..5`) são a interface SDIO do bloco HSI do SoC. Não é um chip SDIO discreto nem `bcmdhd`.

Buscar (para a portagem):

- driver (`SCSC_CORE`/`SCSC_WLAN`/`SCSC_BT`) e `compatible`;
- nome exato do firmware Wi-Fi e Bluetooth;
- `reset-gpios`, `irq-gpios`, wake e clock requests;
- alimentação, reguladores e pinctrl.

Onde buscar:

- DTS de placa da referência 5.10 e DTBO original: nó `scsc_wifibt`, barramento, GPIOs e `firmware-name`/`firmware-path`.
- Kernel Android A12s aberto: driver, headers e arquitetura do chip.
- Partições/vendor da ROM stock: firmwares, manifestos e arquivos de configuração; confira hashes/versão da build.
- Samsung Open Source, build e modelo exatos.
- Documentação do driver/firmware identificado, para naming e formato — sem assumir compatibilidade entre chips.

### 5. Impressão digital — resolvido

Sensor **Goodix GW36T1** via SPI (`spi_1`, CS0, reset `gpg1-1`, IRQ `gpa0-5`, CS `gpp2-1`, supply `VDD_BTP_3P3`/LDO26). O driver foi portado e o node está `okay`. Falta validação em hardware e do HAL.

### 6. Modem — driver portado, nodes desativados

Chip **`s318ap`** com interface SHMEM (não PCIe). O driver CPIF foi integrado e as opções Kconfig habilitadas; os nodes DTS seguem `disabled` até haver tabelas IPC completas e firmware CP compatível para boot/teste.

Buscar (para ativar):

- firmware, `memory-region`, mailboxes;
- reset, power, wake IRQ e alimentação;
- tabelas IPC (`iod`) e parâmetros de link.

Onde buscar:

- DTS de placa da referência 5.10 e DTBO original.
- Kernel Android A12s aberto.
- Samsung Open Source, build SM-A127F correspondente.
- ROM/vendor stock: firmwares, configuração de rádio e serviços de modem.
- Documentação do modem/controlador identificado.

Não copie nós de modem de outro aparelho Exynos 850 sem comprovar a mesma placa e revisão.

## Build

Requisitos: Linux, LLVM/Clang compatível (`clang`, `ld.lld`, `llvm-ar`, `llvm-nm`), `make`, `tar` e `gzip`. Para gerar o pacote AnyKernel3 também é necessário `zip`.

O `build_kernel.sh` procura por padrão o toolchain em `../toolchains/clang/host/linux-x86/clang-r614150` (ou usa `TOOLCHAINS_DIR`/`CLANG_VERSION`). Se o repositório de toolchains não estiver presente, o script tenta usar o LLVM do sistema (`clang`/`ld.lld` no `PATH`). Também é possível apontar um toolchain manualmente com `CLANG_DIR`.

```bash
# opção 1: usar toolchains do projeto
git clone https://github.com/SaneHyuke/toolchains.git ../toolchains
./build_kernel.sh

# opção 2: usar um clang local
CLANG_DIR=/caminho/para/clang ./build_kernel.sh

# opção 3: usar clang/lld já instalados no sistema (no PATH)
./build_kernel.sh
```

Saídas esperadas:

- `arch/arm64/boot/Image.gz`
- `arch/arm64/boot/dts/exynos/exynos850-a12s.dtb`
- `arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r00.dtbo` (DTBO original A12s)
- `arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r01.dtbo` (DTBO original A12s)
- `out/a12s/a12s-modules.tar.gz`
- `out/a12s/IKARIOS-A12s-AnyKernel3.zip` (requer `zip`)
- `out/a12s/IKARIOS-A12s-AnyKernel3.tar.gz` (requer `zip`)

O workflow `.github/workflows/build-a12s.yml` gera o ZIP AnyKernel3. Para incluir `odin.tar`, selecione `odin.tar` ou `both` e informe em `boot_image_path` um `boot.img` completo, compatível e já atualizado com este kernel. O arquivo Odin contém esse `boot.img` como membro `boot.img`; o kernel compilado (`Image.gz`) não substitui a imagem de boot, pois não inclui ramdisk.

Para gerar apenas os pacotes AnyKernel3 (após compilar):

```bash
tools/pack_anykernel.sh --out out/a12s
```

Para validar apenas o device tree após mudanças nos placeholders:

```bash
make ARCH=arm64 LLVM=1 exynos/exynos850-a12s.dtb
```

Isso valida a estrutura do DTS, **não** a segurança elétrica nem a funcionalidade.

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
