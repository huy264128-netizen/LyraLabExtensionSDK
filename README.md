# LyraLab Extension SDK

用 C99 或 C++17 为 [LyraLab](https://github.com/huy264128-netizen/LyraLab) 编写聊天工具、选中文本操作或多阶段初始化逻辑。扩展只需标准库和 SDK 头文件，无需 Qt、MaoTL 或 C++26。按宿主的操作系统、架构和调用约定编译，Linux 生成 `.so`，Windows 生成 `.dll`。

**[下载 v1.0.0](https://github.com/huy264128-netizen/LyraLabExtensionSDK/releases/tag/v1.0.0)** · [C ABI](https://github.com/huy264128-netizen/LyraLabExtensionSDK/blob/v1.0.0/include/LyraLab/extension.h) · [C++17 包装](https://github.com/huy264128-netizen/LyraLabExtensionSDK/blob/v1.0.0/include/LyraLab/extension.hpp) · [清单 Schema](schema/manifest-v1.schema.json)

## 先跑示例

需要 CMake 3.25 以上、Ninja 和 C、C++ 编译器。以下命令会编译、加载并调用两个动态库。测试使用本地模拟宿主，无需安装桌面端或配置模型。

```sh
git clone --branch v1.0.0 https://github.com/huy264128-netizen/LyraLabExtensionSDK.git
cd LyraLabExtensionSDK
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/build/prefix"
```

只需安装 SDK 时，配置阶段加上 `-DLYRALAB_BUILD_EXTENSION_EXAMPLES=OFF`。也可直接解压发布页的 `LyraLabExtensionSDK-1.0.0.zip` 或 `.tar.gz`，将包含 `include/` 和 `lib/` 的目录用作安装前缀。包里的 `share/LyraLabExtensionSDK/examples` 是可以直接复制的 [CMake 工程](examples/CMakeLists.txt)。

在带有扩展管理页的 LyraLab 中打开 **Settings → Extensions → Add extension…**，选择编译出的单个动态库。**Inspect library** 会运行库的构造函数和查询入口，具有当前用户的系统权限。只检查可信来源。核对名称、版本、功能、阶段和 SHA-256 后选 **Add & enable**。

| 产物 | 示例源码 | 验收方式 |
| --- | --- | --- |
| `text_stats` | [textStats.c](examples/textStats.c) · [清单](examples/textStats.json) | 选择 **Try action**，输入 `世界` 并运行，应得到 2 个 Unicode 码点、6 字节、1 行。前台聊天也能看到 `ext_textstats_count` |
| `markdown_quote` | [quote.cpp](examples/quote.cpp) | 选中两行文字，右键选择 **Markdown quote → Format as a quote**，每行都加上 `> `。示例用两个乱序声明的 init 构造并配置状态 |

## 接入自己的工程

将示例的 `quote.cpp` 复制到新目录，添加以下 `CMakeLists.txt`。已有库目标可直接链接 `LyraLab::CABI`，使用 C++ 包装层时链接 `LyraLab::ExtensionSDK`。两者都是仅头文件的目标，后者会为 C++ 源码启用至少 C++17。

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyExtension LANGUAGES CXX)
find_package(LyraLabExtensionSDK 1 CONFIG REQUIRED)
lyralab_add_extension(my_quote quote.cpp)
```

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/sdk/prefix
cmake --build build
```

### 用 Git 子模块固定版本

在自己的 Git 仓库中执行以下命令。随后用 `add_subdirectory(ExtensionSDK)` 替换上面的 `find_package`，配置时可省略 `CMAKE_PREFIX_PATH`。SDK 作为子目录时默认关闭示例和独立测试。

```sh
git submodule add https://github.com/huy264128-netizen/LyraLabExtensionSDK.git ExtensionSDK
git -C ExtensionSDK checkout v1.0.0
git add .gitmodules ExtensionSDK
```

其他人克隆主工程后，执行 `git submodule update --init -- ExtensionSDK` 即可取得提交中固定的版本。无需 CMake 的项目也可直接加入 `include/` 搜索路径，编译共享库并导出下述入口。扩展安装时只复制一个库文件，运行时依赖应静态链接或由目标系统提供。

### 直接用 JSON 写清单

纯 C 工程可将 [textStats.c](examples/textStats.c) 和 [textStats.json](examples/textStats.json) 放在同一目录。

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyCounter LANGUAGES C)
find_package(LyraLabExtensionSDK 1 CONFIG REQUIRED)
lyralab_add_extension(my_counter textStats.c MANIFEST textStats.json)
target_compile_features(my_counter PRIVATE c_std_99)
```

`MANIFEST` 接受相对于当前源码目录的路径或绝对路径。CMake 会检查 32 KiB 上限和 JSON 对象格式，生成目标私有的 `<LyraLab/manifest.h>`。包含它后用 `LYRA_EXTENSION_V1(lyraManifest, countText)` 导出入口。清单会嵌入动态库，修改 JSON 后重新构建即可更新。也可像 C++ 示例那样在源码中声明静态字符数组，省略此参数。

可以在编辑器中关联 [JSON Schema](schema/manifest-v1.schema.json) 检查字段和类型。不要把 `$schema` 写进清单。桌面端还会检查按 UTF-16 计数的文本长度、组内重名、必填参数是否已声明，以及操作和回调是否配套。

## C ABI v1

包含 `<LyraLab/extension.h>`。每个库只定义一次 `lyra_extension_query(uint32_t abi)`。查询返回指向 `LyraExtensionV1` 的只读指针，版本不支持时返回空指针。描述符、清单、init 数组和函数的生命周期覆盖整个加载期。Windows 回调使用 `LYRA_CALL`。结构体按平台默认对齐，跨界只传固定宽度整数、指针和声明的 C 结构体。

| 定义方式 | 用途 |
| --- | --- |
| `LYRA_EXTENSION_V1(manifest, invoke)` | 无初始化阶段 |
| `LYRA_EXTENSION_WITH_INIT_V1(manifest, steps, invoke, shutdown)` | 传真实的静态数组，宏计算其元素数。仅初始化的库可以把 `invoke` 设为 `0` |
| `LYRA_DEFINE_EXTENSION_V1(manifest, count, list, invoke, shutdown)` | 显式传入元素数和指针。无清理函数时传 `0` |

清单参数和 `LYRA_LITERAL` 接受以零结尾的字符数组或字面量。传指针时请手动填写 `LyraStringView{data, size}` 的两个字段。长度是 UTF-8 字节数，末尾不计终止符，读入时也不能假定有终止符。

### 一个库多次 init

下面的完整 C99 示例可直接编译。宿主先执行下标 1，再执行下标 0 和 2。同一个函数声明两次就调用两次。

```c
#include <LyraLab/extension.h>

static int32_t LYRA_CALL prepare(LyraInitContextV1 *ctx) {
  static int counter;
  counter = 0;
  ctx->state = &counter;
  return LYRA_OK;
}

static int32_t LYRA_CALL step(LyraInitContextV1 *ctx) {
  if (!ctx->state)
    return LYRA_ERROR;
  ++*(int *)ctx->state;
  return LYRA_OK;
}

static const LyraInitV1 steps[] = {
    LYRA_INIT(step), LYRA_INIT_AT(-5, prepare), LYRA_INIT(step)};
static const char manifest[] =
    "{\"id\":\"startup\",\"name\":\"Startup\",\"version\":\"1\","
    "\"description\":\"Run three initialization steps.\"}";
LYRA_EXTENSION_WITH_INIT_V1(manifest, steps, 0, 0)
```

- 每项是 `{int32_t id, LyraInitFnV1 init}`，默认 ID 为 `0`。每库最多 64 项。宿主按安装顺序拼接所有已启用库的数组，再按 ID 从小到大稳定排序。相同 ID 先看安装顺序，再看库内声明顺序。负数、零、正数、重复 ID 和重复函数均有效。
- `ctx->index` 是本库数组中从零开始的原始下标，`ctx->id` 是当前阶段。第一次调用的 `state` 为空。修改后的指针只传给本库的后续阶段、`host->state` 和 `shutdown`。内存由扩展分配和释放。
- 返回 `LYRA_ERROR` 会跳过本库余下阶段和功能注册。正常退出或 init 返回错误时，宿主会调用可选的 `shutdown(state)`，清理函数要能处理空状态或部分初始化。超时、强制终止和崩溃时无法保证执行。
- 启动、安装或重新启用会重新创建已启用扩展的实例，按全局顺序重新初始化。不要把跨次运行需要的数据只放在内存里。

### 清单与调用

清单是 UTF-8 JSON 对象，最大 32 KiB。必填 `id`、`name`、`version`、`description`，可选 `tools` 和 `selectionActions`，两组各至多 8 项。操作名在组内唯一。v1 拒绝未知字段。没有任何操作时至少提供一项 init。

- 扩展 ID 匹配 `[a-z][a-z0-9]{0,23}`，操作名和参数名匹配 `[a-z][a-z0-9_]{0,31}`。显示名称和操作标题最多 64 个 UTF-16 码元，版本 32，说明 512，工具说明 1024。标签不含控制字符。
- 工具声明 `name`、`description`、`parameters`。参数是 `type: object`、包含 `properties` 和 `additionalProperties: false` 的封闭对象，可列出 `required`。最多 32 个属性，属性仅接受 `type` 和可选的 `description`，类型支持 string、integer、number、boolean。模型看到的名字带 `ext_<id>_` 前缀。
- 选区操作声明 `name` 和 `title`。用户选中菜单项后，宿主传入 `{"text":"所选内容"}`。调用用 `kind` 区分 `LYRA_CALL_TOOL` 和 `LYRA_CALL_SELECTION`，`name` 始终是库内短名。
- `invoke` 在子进程中串行执行。参数 `argumentsJson` 是不超过 64 KiB 的 UTF-8 JSON 对象，顶层字符串可通过 `readString` 读取。返回前必须调用一次 `writeResult` 写入最多 256 KiB 的 UTF-8 文本。两个回调成功时返回 1。业务结果由 `invoke` 返回的 `LYRA_OK` 或 `LYRA_ERROR` 表示，错误也要写入说明。
- 宿主在 `writeResult` 中复制内容。所有借用指针只在本次调用期间有效。不要跨线程调用宿主回调、让异常跨过 C ABI，或读写子进程的标准输入输出。

### C++17 包装

`<LyraLab/extension.hpp>` 提供 `lyra::sdk::invoke<handler>`。处理函数接收 `lyra::sdk::Call`，返回 `lyra::sdk::Result{text, isError}`。包装层写回一次结果，将异常和过长的返回值转为错误。可通过 `name()`、`isSelection()`、`arguments()` 和 `string(key)` 读取输入。`string(key)` 用 `std::nullopt` 区分缺失或类型错误的字段与空字符串。

需要跨调用保存状态时，可像 [quote.cpp](examples/quote.cpp) 那样将 `lyra::sdk::State<T>::create` 排在首个阶段，将 `State<T>::destroy` 作为清理函数。构造失败会返回 `LYRA_ERROR`。在处理函数中通过 `call.state<T>()` 读取指针，所有阶段必须使用同一个类型。`T` 应能默认构造且析构时不抛异常。自行编写的 init 和 shutdown 仍须遵守 C 回调约定。
