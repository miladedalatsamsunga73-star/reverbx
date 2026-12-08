# ReverbX

ریورب اورجینال برای مک و ویندوز. فرمت‌ها: **VST3** و **AU** (AU فقط روی مک).

این پروژه از صفر نوشته شده است. هیچ کدی از SLIMZ یا سازنده دیگری کپی نشده است.
چیدمان رابط شبیه SLIMZ REVERB X است، ولی رنگ‌ها، نام و کنترل‌ها فرق دارند.

## امکانات

- پنج حالت: Room, Plate 1, Plate 2, Hall, Shimmer
- Decay از ۰.۲ تا ۶۰ ثانیه، برای فضای عمیق و سینمایی
- Diffusion: مقدار پراکندگی اولیه
- Mod Rate و Mod Depth: مدولاسیون تپ‌های تأخیر برای جلوگیری از صدای فلزی
- Pre-Delay, Size, Damp, Low Cut, High Cut, Width, Output
- Ducking: ریورب وقتی صدا می‌آید کم می‌شود و در سکوت برمی‌گردد
- Shimmer: تیل یک اکتاو بالاتر و بازخورد آن
- Pulse: حرکت ریتمیک، همگام با تمپو یا با نرخ آزاد
- Clean: کنترل تیل برای کم‌کردن انباشت صدا
- هفت پریست آماده: Init, Cinematic Hall, Deep Space, Dark Plate, Vocal Room, Shimmer Cloud, Cathedral 20s

تفاوت مهم: **AI Reverb Clean** در نسخه اصلی از مدل هوش مصنوعی استفاده می‌کند.
در این پروژه Clean یک پردازش دینامیک ساده است، نه هوش مصنوعی.

موتور: ۸ خط تأخیر با ماتریس Hadamard، چهار آل‌پس انتشار در ورودی، دمپینگ در مسیر بازخورد.

## ساختار

```
Source/reverbx/ReverbXCore.h        موتور ریورب. بدون JUCE.
Source/PluginProcessor.*            پلاگین VST3/AU با JUCE
Source/PluginEditor.*               رابط کاربری و پریست‌ها
Testing/core_test.cpp               تست موتور با g++
CMakeLists.txt                      تنظیم بیلد
.github/workflows/build-macos.yml   بیلد خودکار روی مک
```

## بیلد روی مک

پیش‌نیاز: Xcode و CMake.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

فایل‌های خروجی:

```
build/ReverbX_artefacts/Release/VST3/ReverbX.vst3
build/ReverbX_artefacts/Release/AU/ReverbX.component
```

نصب:

```bash
cp -R build/ReverbX_artefacts/Release/VST3/ReverbX.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R build/ReverbX_artefacts/Release/AU/ReverbX.component ~/Library/Audio/Plug-Ins/Components/
```

برای Logic، بعد از نصب برنامه را یک بار ببند و باز کن. یا این را بزن:

```bash
killall -9 com.apple.audio.CoreAudioServer
```

اولین بار macOS ممکن است پیام امنیتی بدهد. در Settings > Privacy & Security گزینه Allow را بزن.

## بیلد روی ویندوز

Visual Studio 2022 با ابزار C++ و CMake را نصب کن. بعد:

```bat
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

فایل خروجی: `build\ReverbX_artefacts\Release\VST3\ReverbX.vst3`

## بیلد خودکار روی GitHub (بدون مک)

1. تب Actions را باز کن.
2. ورک‌فلوی «Build macOS plugin» را انتخاب کن و Run workflow را بزن.
3. از بخش Artifacts فایل `ReverbX-macOS` را دانلود کن.

## تست موتور بدون DAW

```bash
g++ -O2 -std=c++17 Testing/core_test.cpp -o Testing/build/core_test
./Testing/build/core_test
```

تست این‌ها را چک می‌کند: خروجی محدود و بدون NaN است، تیل وجود دارد، و Decay بلندتر تیل بلندتری می‌دهد.

## محدودیت‌ها

- پوسته (skin) قابل تغییر ندارد.
- کد لایه پلاگین (JUCE) روی ماشین توسعه بیلد نشد. فقط موتور DSP تست شد.
