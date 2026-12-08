<h1 align="center">𝐻𝒾 𝓉𝒽𝑒𝓇𝑒, 𝐼'𝓂 <a href="https://t.me/Cocosik1558" target="_blank">𝒫𝑒𝓉𝑒𝓇 𝒩𝑔𝓊𝑒𝓃</a> 
<img src="https://github.com/blackcater/blackcater/raw/main/images/Hi.gif" height="32"/></h1>
<h3 align="center">Студент 3-го курса СибГУТИ | Факультет ИВТ | Группа ИКС-433</h3>
<p align="center">
  <img src="https://readme-typing-svg.demolab.com?font=Fira+Code&pause=1000&width=435&center=true&lines=Software+Defined+Radio+(SDR);Adalm-Pluto+SDR+%26+GNU+Radio;We+are+making+the+future+better." alt="Typing SVG" />
</p>

<p align="center">
  <img src="docs/images/practice.png" alt="SDR Practice" width="600">
</p>

# Учебная / Производственная практика - SDR (2026-2027 гг.)

**Студент:** Нгуен Зуй-Ань Куеевич  
**Группа:** ИКС-433  
**Учебное заведение:** СибГУТИ (Сибирский государственный университет телекоммуникаций и информатики)  
**Преподаватели:** Ахпашев Р.В., Калачиков А.А., Попович И.А.  
**Учебные материалы:** [Платформа Yonote](https://sibsutis-rush.yonote.ru/share/bc7d3333-c679-4bb7-881a-9664c2e19313)


## Структура проекта

```text
SDR_practic/
├── docs/
├── gui/
├── include/
├── lib/
├── src/
├── test/
├── CMakeLists.txt
├── build_libs.sh
├── run.sh
└── README.md
```

* **`docs/`** - отчеты, документация и графические материалы по лабораторным работам.
* **`gui/`** - графический анализатор сигналов на Dear ImGui + ImPlot (`sdr_gui`).
* **`include/`** - заголовочные файлы с конфигурацией и интерфейсами модулей.
* **`lib/`** - сторонние библиотеки и сабмодули (`SoapySDR`, `SoapyPlutoSDR`, `libiio`, `libad9361-iio`).
* **`src/`** - исходный код приложений на C++ (`tx_main.cpp`, `rx_main.cpp`, `sdr_device.cpp`, `tx_signal.cpp`).
* **`test/`** - скрипты проверки и визуализации сигналов на Python.
* **`CMakeLists.txt`** - конфигурация сборки основного проекта в CMake.
* **`build_libs.sh`** - скрипт автоматической сборки зависимостей из `lib/` в локальные папки `install/`.
* **`run.sh`** - единый скрипт одновременного запуска передатчика и приёмника (`./run.sh <адрес1> <адрес2>`).

---

## Сборка и запуск проекта

### 1. Требования и зависимости

Для сборки и работы с **Adalm-Pluto SDR** необходимы компилятор C++ (`g++`), CMake, библиотеки взаимодействия с USB и IIO, а также SDL2/OpenGL и Python для визуализации сигналов.

Установка системных пакетов в Ubuntu / Debian:

```bash
sudo apt update
sudo apt install -y build-essential cmake git \
    libusb-1.0-0-dev libxml2-dev libbison-dev flex libcdk5-dev \
    libsdl2-dev libgl-dev \
    python3-numpy python3-matplotlib python3-tk
```

Причина по которой проект написан на OC - linux

Из-за того, что Window не способен захватить интерфейс PlutoSDR. Windows система накатывает свои драйвера, libusb не может забрать нужный интерфейс. Так еще все усугубляется, когда второй PlutoSDR подключается.

---

### 2. Клонирование и сабмодули

При клонировании репозитория необходимо инициализировать все сабмодули (`lib/` и `gui/third_party/` - `imgui`, `implot`):

```bash
git clone --recursive <URL_ВАШЕГО_РЕПОЗИТОРИЯ>

# Либо если репозиторий уже склонирован без --recursive:
git submodule update --init --recursive
```

Также `./build_libs.sh` автоматически выполняет `git submodule update --init --recursive`, если сабмодули еще не загружены.

---

### 3. Сборка зависимостей (lib/)

Для автоматической сборки всех 4 библиотек в локальные каталоги `install/` используйте скрипт:

```bash
./build_libs.sh
```

---

### 4. Сборка проекта

Сборка бинарников `main_tx`, `main_rx` и `sdr_gui`:

```bash
mkdir -p build
cd build
cmake ..
make -j$(nproc)
cd ..
```

---

### 5. Поиск устройств и запуск

Для поиска подключенных плат Adalm-Pluto выполните:

```bash
SoapySDRUtil --find="driver=plutosdr"
# либо
iio_info -s
```

Одновременный запуск передатчика и приёмника выполняется единым скриптом [run.sh](run.sh), куда передаются адреса обоих устройств (IP или USB URI):

```bash
./run.sh 192.168.2.1 192.168.3.1
# или по USB:
./run.sh 3.2.5 6.2.5
```

---

### 6. Визуализация принятых отсчетов

Принятые сэмплы сохраняются в бинарный файл `pluto1.pcm` (формат **CS16** - чередующиеся 16-битные целые числа `Real (I)` и `Imag (Q)`).

Для визуализации сигнала можно использовать графический анализатор на ImGui (`sdr_gui`) или Python-скрипт [test/test_success.py](test/test_success.py):

```bash
./build/sdr_gui pluto1.pcm
# или на Python:
python3 test/test_success.py
```

---

## Практические работы

| № | Название практической работы | Отчет | Статус |
|:-:|-----------------------------|:-----:|:------:|
| **1** | Архитектура Adalm Pluto SDR. GNU Radio. Построение радио-приёмника | [practice_1](docs/practice_1/README.md) | **Сделано** |
| **2** | GNU Radio. Построение радио-приёмника, радио-передатчика | [practice_2](docs/practice_2/README.md) | **Сделано** |
| **3** | Знакомство с библиотеками Soapy SDR, Libio для работы с Adalm Pluto SDR. Инициализация SDR-устройства. Работа с буфером: получение цифровых IQ-отсчетов | [practice_3_4](docs/practice_3_4/README.md) | **Сделано** |
| **4** | Работа с буфером: получение цифровых IQ-отсчетов | [practice_3_4](docs/practice_3_4/README.md) | **Сделано** |
| **5** | Прием-передача сэмплов на 2 SDR. | [practice_5](docs/practice_5/README.md) | **Сделано** |
| **6** | Рефакторинг архитектуры, Свёртка и реализация GUI (ImGui) | [practice_6](docs/practice_6/README.md) | **Сделано** |

---

## Что было сделано

- Освоена работа с **Adalm-Pluto SDR** в **GNU Radio** (FM-приёмник, анализ спектра Wi-Fi 2.4 ГГц).
- Выполнен переход к С, а позже к C++ (для работы с ImGui), работа с PlutSDR через библиотеки **SoapySDR** и **libiio** с метками(`timestamp_every=1920`).
- Разделены передатчик и приёмник для одновременной работы двух PlutoSDR (`TX -> RX`), настроена потоковая передача и запись IQ-отсчётов.
- Реализована цифровая модуляция, апсемплинг (`sps = 10`) и линейная свёртка в модуле [src/tx_signal.cpp](src/tx_signal.cpp).
- Разработан Gui, визуализация сигнала на **Dear ImGui + ImPlot** ([gui/sdr_gui.cpp](gui/sdr_gui.cpp)), отображающий осциллограмму `I/Q` и фазовое созвездие в реальном времени.

## Результат работы **WEEK-6**

- Настроена устойчивая передача BPSK-пачек между двумя Adalm-Pluto SDR через единый скрипт запуска [run.sh](run.sh) (`rx+gui`, затем `tx`).
- Все отчёты, графики и подробная инструкция по сборке и запуску вынесены в [docs/README.md](docs/README.md).

<p align="center">
  <img src="docs/images/practice_6_1.png" alt="Просто картинка" width="600">
</p>

Пачки сэмплов отправляются периодически.

<p align="center">
  <img src="docs/images/practice_6_2.png" alt="Просто картинка" width="600">
</p>

Видно, что пока без синхранизации (расходятся I и Q).
