# Task_0 README

## 单目标直接构建

### 解决思路
    1.-任务文件夹Task_0下生成`CMakeLists.txt`
      -声明基础配置（cmake版本、基础名称、语言）
      -开启编译命令导出
      -将指定cpp文件构建为 `analyzer` 可执行文件
    2.创建build文件夹，配置并编译，运行

### 遭遇的困难
    1.**运行时找不到数据文件**  第一次直接在`build`目录下运行`./analyzer`时报错，原因是当前目录找不到`data/`文件夹。通过`cd ..`回到根目录，运行 `./build/analyzer`解决。
    2.**Git 提交混杂缓存文件**：源代码管理中出现了自动生成的`.idx`，差点被一起提交，后续将其加入`.gitignore`解决。
    3.不熟悉cmake与markdown的语法，在完成task中学习


## 附加题：静态库与复用

### 解决思路
    1.使用`add_library(... STATIC ...)`将modules的core、stats、io分别打包为三个静态库。
    2.使用`target_include_directories(... PUBLIC ...)`确定被依赖文件路径，确保依赖这些库的程序或库能够找到`.hpp`文件。
    3.使用`target_link_libraries(... PRIVATE ...)`建立私有依赖关系，
    -`stats_lib`和`io_lib`以PRIVATE形式依赖`core_lib`。
    -可执行程序 `analyzer`链接`stats_lib`和`io_lib`。
    -新增可执行程序`validator`仅链接`io_lib`不链接 `stats_lib`，实现明确边界、隔离无关代码。

### 遭遇的困难
    1. **PUBLIC和PRIVATE**：不理解，给新程序设置属性时不知道选什么。查阅资料后知道了，头文件路径PUBLIC，任何链接了这个库的程序或库都能找到头文件，而库之间的依赖常用 PRIVATE，是内部细节。
    2. **CMake编译不完整**：重新配置编译后，发现没生成`analyzer`和`validator`。排查后发现是修改`CMakeLists.txt`后忘记保存了，导致CMake编译的还是旧文件。保存后重新执行解决。
    3.不熟悉提交规范，简单了解了。
