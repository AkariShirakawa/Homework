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
