<div>
    <div style='height:1000px;width:90%'>
        <div style='border-top:1px solid'> </div>
        <div style='margin-top:10%;font-size:28px;width:100%;heigth:80%;font-width:600;letter-spacing:2px;text-align:center'>
            <span style=''>毕昇 C 用户手册</span>
        </div>
    </div>
</div>
<div style=“package-break-after:always;“></div>

## 简介

在系统编程领域，C/C++ 是应用最广泛的编程语言。在硬件资源十分受限的嵌入式场景下，C 语言使用的最多，但使用 C 语言编码存在很多痛点问题，比如 C 语言中指针使用带来的内存安全问题，C 语言缺乏原生的并发支持，以及一些基础的编程抽象(如泛型等)。近年来，在系统编程语言领域有不少探索的工作，比如 Rust，主打内存安全(所有权，生命周期，borrow checker 等)和并行并发(无栈协程)。Rust 是一门全新的编程语言，采用了和 C/C++ 完全不同的语言设计，学习曲线陡峭，也无法解决存量代码开发的问题。

在这个背景下，毕昇 C 采用了不同的策略，它基于 C 语言做了很多增强的设计，比如更强的内存安全特性，语言层面支持并发等，且可以在存量代码中渐进式的使用这些特性而不用完全重写已有代码。可以认为，毕昇 C 是 C 语言的一个超集。这本用户手册，将从以下三个方面介绍毕昇 C ：
- 基础编程抽象：成员函数，_Trait，泛型
- 内存安全：所有权，借用
- 并发：无栈协程

> 提示：毕昇C语言提供了一系列语言特性，其中部分特性目前属于低优先级特性。低优先级特性（使用⚠️标记）尚未经过充分测试，且在未来可能发生重大变更，需使用`-fbsc-experimental`编译选项开启，请谨慎使用。

## 1. 入门指南

### 1.1. 构建与安装

在使用毕昇C语言开发程序之前，需要先构建并安装毕昇C语言的编译器。毕昇C语言的编译器基于LLVM项目，因此其构建与安装过程与LLVM相同。

首先，克隆毕昇C编译器项目仓库：

```shell
$ git clone https://gitcode.com/bisheng_c_language_dep/llvm-project.git
$ cd llvm-project
```

然后，使用`cmake`和`ninja`构建毕昇C编译器：

```shell
$ mkdir build && cd build
$ cmake -G "Ninja" -DENABLE_BSC=ON -DLLVM_ENABLE_PROJECTS="clang" -DCMAKE_BUILD_TYPE=Release -DLLVM_USE_LINKER=lld -DBUILD_SHARED_LIBS=OFF -DLLVM_TARGETS_TO_BUILD="X86" -DCMAKE_INSTALL_PREFIX=<install_dir> ../llvm
$ ninja
```

最后，使用`ninja install`安装上一步构建的毕昇C编译器，安装目录为 `<install_dir>`：

```shell
$ ninja install
```

可选构建: 毕昇C编译器项目中还提供了毕昇C标准库`libcbs`，用于支持毕昇C语言的开发。

```shell
$ cd llvm-project
$ mkdir build_libcbs && cd build_libcbs
$ cmake -G "Ninja" -DENABLE_BSC=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=<install_dir>/bin/clang -DCMAKE_INSTALL_PREFIX=<install_dir> ../libcbs
$ ninja stdcbs
$ ninja install
```

至此，毕昇C编译器的构建与安装就完成了。可以将 `<install_dir>/bin` 添加到环境变量 `PATH` 中，方便后续使用。

### 1.2. 第一个毕昇C程序

如下示例中，我们创建一个名为 bsc_project 的目录，创建 demo.cbs 源程序文件，并键入以下内容。

注：毕昇 C 的源码文件以 .cbs 为后缀。

```shell
$ mkdir -p bsc_project && cd bsc_project
$ touch demo.cbs
```

向demo.cbs写入如下内容：

```c
#include <stdio.h>

T max<T>(T a, T b) {
    return a > b ? a : b;
}

int main() {
    printf("max int   = %d\n",   max<int>(3, 7));       // expected result: 7
    printf("max float = %.1f\n", max<float>(3.5, 2.1)); // expected result: 3.5
    return 0;
}
```

使用编译命令编译该文件，得到可执行文件，如下：

```shell
$ clang demo.cbs -o demo
$ ./demo
max int   = 7
max float = 3.5
```

输出如上结果，说明你已经成功应用了毕昇 C 的泛型特性。同一个 `max` 函数既能作用于 `int` 又能作用于 `float`，无需为每种类型重复编写实现。

## 2. 开发效率

### 2.1. 成员函数 ⚠️

> ⚠️ 警告
>
> 成员函数目前是一个低优先级特性，可能存在错误和未定义的行为，请谨慎使用。

#### 2.1.1. 概述

在 C 语言里，如果我们想表达某个类型的数据(data)有对应的某个方法(operation)，一般使用全局函数，让这个数据类型作为入参，如下：
```c
#include<stdio.h>
struct Data{
  int x;
};

void print_data(struct Data* data) {
    // 提供 print data 的实现逻辑
    printf("print data\n");
}

int main() {
    struct Data data = {.x = 1};
    print_data(&data);// expected result: print data
    return 0;
}
```

类似的，针对 int 类型我们可能需要 `print_int` 的函数，针对 float 类型需要 `print_float` 的函数，这不是一件令人愉快的事情，我们希望有一种更简洁的方式去表达类型与方法关联这件事，这就是为C语言引入成员函数的部分动机。引入成员函数后，上面例子的代码可以这么写：
```c
#include<stdio.h>
struct Data{
  int x;
};

void struct Data::print(struct Data* this) {
    // 提供 print data 的实现逻辑
    printf("print data\n");
}

void int::print(int* this) {
    // 提供 print int 的实现逻辑
    printf("print int\n");
}

void float::print(float* this) {
    // 提供 print float 的实现逻辑
    printf("print float\n");
}

int main() {
    struct Data data = {.x = 1};
    int a = 1;
    float b = 1.0;
    data.print();// expected result: print data
    a.print();// expected result: print int
    b.print();// expected result: print float
}

```

如果，我们想表达某些类型具有一组相似的行为，比如上面例子中的 `print` ，我们可以定义一个 `_Trait`，然后让 `struct Data` `int` `float` 等类型实现这个 `_Trait` 。成员函数和 `_Trait` 相结合，非常有表达力。关于 `_Trait` 的介绍，参考后续章节。

下面，我们简单介绍下毕昇 C 成员函数的一些具体规则：

#### 2.1.2. 基本语法

当我们想为某个类型增加一个成员函数时，我们只需要在普通函数定义的语法基础上，在函数名如 foo 前，增加 `typename::foo`，如下所示：
```c
void foo1() {
  // do nothing
};

void int::foo2(int* this) { // 实例成员函数，第一个入参是 This 指针，指向当前int类型的实例
  // do something
}

void int::foo3(int this) { // 实例成员函数，第一个入参是 This 实例，不是 This 指针
  // do something
}

void int::foo4() { // 静态成员函数
  // do something
}

```

其中，type-name 可以是基础类型如 `int`, `float` 等，也可以是用户自定义的结构体等，符合 C 语言对类型的定义规则，此外可以使用`This` 来简化表示当前类型。下面是更多的用法示例：

```c
// case 1
void int::print(int* this); // 声明

void int::print(int* this){ // 定义
    printf("int::print");
}

// case 2
struct S1{};
// 错误使用 S，在 C 语言里 struct S 才是一个类型
void S1::print(struct S1* this); // error: must use 'struct' tag to refer to type 'S'
void struct S1::print(struct S1* this); // Ok，修正后的声明

// case 3
typedef struct {
}S2;
void S2::print(S2* this); // Ok, S2 是 typedef 后的 struct S2

// case 4
void S2::print(This this); // Ok, This 表示当前类型 struct S2
void S2::print(This* this); // Ok, This* 表示指向当前类型 struct S2 的指针

```

采用这样的语法设计有一个好处，那就是我们很方便就可以给已有类型增加成员函数而不用侵入式修改源码。

#### 2.1.3. 关于 `this`

在上面的成员函数的例子中，如果函数参数中以 `this` 开头，则该函数为实例成员函数，并且此时 `this` 必须为第一个参数，它表示该成员函数对应类型实例(This this)、或指向该实例的指针(This* this)，它是一个“实例成员函数”。如果成员函数参数列表中，没有 `this` 存在，则表示这是一个“静态成员函数”。
```c
typedef struct {/*...*/} M;
void M::f(M* this, int i) {} // 实例成员函数

typedef struct {/*...*/} N;
void N::f() {} // 静态成员函数

int main() {
    M x;
    x.f(1); // Ok
    M::f(&x, 1); // Ok
    M* x1 = &x;
    x1->f(1); // Ok

    N y;
    y.f(); // Err: y does not have instance member function, use N::f instead.
    N::f(); // Ok
    return 0;
}

```
对于实例成员函数(第一个入参为`this`)，其调用方式有两种：

(1) 和访问成员变量类似，实例类型调用用 `.` 符号，如 `x.f(1)`；指针类型调用，用 `->` 符号，如 `x1->f(1)`。

(2) 普通函数调用方式，如 `M::f(&x, 1)`。

对于静态成员函数，其调用方式和调用普通全局函数类似，区别只是函数名变成 `type-name::func-name`，如 `N::f()`。

#### 2.1.4. 其他规则

- 成员函数支持声明和定义分开，如下：
```c
// 声明
const char* int::to_string(const int* this) ;

// 定义
const char* int::to_string(const int* this){
    // to_string 的实现，略
}

```
- 新增成员函数不影响原类型的 layout 包括 size 和 alignment
- 成员函数不支持重载和重定义
- 成员函数的名字不允许与成员变量相同，适用于 struct, union, enum 等
- 成员函数允许赋值给函数指针。
- 禁止对 cv-qualified type (被类型修饰符修饰的类型，如 const int 等) 添加成员函数
- 禁止对 “函数类型” "数组类型" "指针类型" 添加成员函数
- `this`指针允许被const/volatile等修饰符修饰
- 不允许给 incomplete type 扩展成员函数，incomplete type 即为那些声明了但未完整定义的类型
- 不允许给`void`类型扩展成员函数
- 如果两个头文件中对同一个类型扩展了同名的成员函数，那么在一个编译单元中包含这两个头文件，会导致编译错误
- 当前暂时禁止通过整数字面量、浮点数字面量、复合类型字面量直接调用成员函数

### 2.2. 泛型

泛型用于定义一组结构或实现相同、但所使用的类型或常量值不同的函数和类型。定义泛型时，使用泛型形参表示这些差异；使用泛型时，通过泛型实参确定具体的函数或类型。
这样，同一算法或数据结构只需定义一次，编译器仍可以根据具体的泛型实参进行静态类型检查。

例如，在标准 C 代码中，对`int`和`double`执行加法需要分别定义函数：

```c
int add_int(int lhs, int rhs) {
  return lhs + rhs;
}

double add_double(double lhs, double rhs) {
  return lhs + rhs;
}
```

两个函数除参数和返回值类型外完全相同。当同一算法需要支持更多类型时，这种写法会带来大量重复代码。
使用毕昇 C 的泛型函数，只需定义一次上述加法操作：

```c
T add<T>(T lhs, T rhs) {
  return lhs + rhs;
}

int main(void) {
  int sum1 = add<int>(1, 2);
  double sum2 = add<double>(1.0, 2.0);
  return sum1 + (int)sum2 - 6;
}
```

泛型函数`add<T>`不依赖某个具体类型。同一定义既可用于`int`，也可用于`double`，因而无须针对每种类型重复编写函数。

毕昇 C 支持泛型函数、泛型结构体、泛型联合体和泛型类型别名四种泛型，以下代码进一步展示了泛型的定义和使用：

```c
T add<T>(T lhs, T rhs) { // 泛型函数 add
  return lhs + rhs;
}

struct Array<T, int N> { // 泛型结构体 Array
  T data[N];
};

typedef Pointer<T> = T *; // 泛型类型别名 Pointer

int main(void) {
  int sum1 = add<int>(1, 2); // 显式指定泛型实参 int
  double sum2 = add<double>(1.0, 2.0); // 显式指定泛型实参 double

  struct Array<int, 4> values = {{1, 2, 3, 4}}; // 使用泛型结构体类型声明对象
  Pointer<int> pointer = &values.data[0]; // 使用泛型类型别名声明对象

  return 0;
}
```

上述示例中，`add<T>`是泛型函数，尖括号`<>`是泛型形参列表，其中声明了类型泛型形参`T`。
调用`add<int>(1, 2)`和`add<double>(1.0, 2.0)`时，分别通过泛型实参列表`<int>`和`<double>`指定泛型实参。
`Array<T, int N>`是同时包含类型泛型形参`T`和常量泛型形参`N`的泛型结构体，`Array<int, 4>`中的`int`和`4`是它的泛型实参。
`Pointer<T>`是泛型类型别名，`Pointer<int>`表示`int *`类型。使用确定的泛型实参替换泛型形参并形成具体函数或类型的过程称为泛型实例化。

本章以下各节从泛型的声明与定义以及泛型的使用两部分介绍泛型函数、泛型结构体和联合体以及泛型类型别名。

#### 2.2.1. 泛型的声明与定义

##### 2.2.1.1. 泛型函数

1. 在声明或定义函数时，在函数名之后、`(`之前添加由`<>`包裹的**泛型形参列表**，即可将该函数声明或定义为泛型函数。
   泛型函数声明和定义的具体语法如下：

   ```text
   direct-declarator :
     ....
     direct-declarator < generic-parameter-list > ( parameter-type-list_opt )

   function-definition :
     declaration-specifiers declarator compound-statement
   ```

   ```c
   T f1<T>(T a, int b); // 声明泛型函数 f1，有一个类型泛型形参 T
   T f2<T, int N>(T a, int b); // 声明泛型函数 f2，有一个类型泛型形参 T 和常量泛型形参 N
   T f3<T, U>(T a, U b) { // 声明并定义泛型函数 f3，有两个类型泛型形参 T 和 U
     return a;
   }
   ```

   其中，泛型形参列表由一个或多个**泛型形参**组成，多个泛型形参之间使用逗号`,`进行分隔。
   毕昇 C 支持两种泛型形参，即类型泛型形参和常量泛型形参。其中类型泛型形参由单个标识符声明，常量泛型形参由类型和标识符组成。
   泛型形参列表及泛型形参的具体语法表示如下：

   ```text
   generic-parameter-list :
     generic-parameter
     generic-parameter-list , generic-parameter

   generic-parameter :
     identifier
     parameter-declaration
   ```

   对于泛型形参，还有以下规则：
   1. 对于类型泛型形参，在声明时不能带类型限定符。
   2. 对于常量泛型形参，其类型可以是整数类型，也可以由其前面声明的类型泛型形参指定。
   3. 在泛型形参列表中，泛型形参从声明之后可见，后面的形参可以使用前面的形参。
   4. 在泛型形参列表之外，泛型形参在其所属的泛型声明或定义中可见。对于泛型函数，这包括泛型函数的返回类型、函数形参列表和函数体；对于泛型结构体或联合体，这包括成员声明；对于泛型类型别名，这包括别名表示的类型。
   5. 同一泛型形参列表中的形参不能同名。在形参的作用域内，不能再次声明同名标识符；若外层作用域已有同名标识符，该名称指代泛型形参。

   ```c
   void f1<const T>(void); // error: 类型泛型形参的声明不能带有类型限定符
   void f2<float N>(void); // error: 常量泛型形参不支持 float 类型
   void f3<_Bool N>(void); // ok, 常量泛型形参支持 _Bool 类型
   void f4<T, T N>(void) { // ok, N 的类型由前面声明的类型泛型形参 T 指定
     int a[N];
   }

   T f5<T, T N>(T a[N]) { // N 可以使用此前声明的 T；T 可用于返回类型
     T result = a[N - 1]; // T 和 N 在函数体中可见
     return result;
   }

   void f6<T, T>(void); // error: 泛型形参不得同名

   void f7<T>(void) {
     int T = 2; // error: 不能再次声明同名标识符
   }

   typedef int T;
   T f8<T>(T t) { // 返回类型使用泛型形参 T
     return t;
   }
   ```

2. 泛型函数只能声明或定义在文件作用域。

   ```c
   void f1(void) {
     void f2<T>(void); // error: 在非文件作用域声明泛型函数
   }
   ```

3. 在一条函数声明中可同时声明多个非泛型函数或一个泛型函数，不允许在一条函数声明中声明多个泛型函数或同时声明泛型函数和非泛型函数。

   ```c
   void f1(void), f2(int, int); // ok
   void f3<T>(T a), f4(void); // error: 一条函数声明中同时声明了泛型函数和非泛型函数
   void f5<T>(T a), f6<U>(U a, U b); // error: 一条函数声明中声明了多个泛型函数
   ```

4. 在一个翻译单元内，泛型函数不能与非泛型函数同名。

   ```c
   void f1(void); // 声明非泛型函数 f1
   void f1<T>(void); // error: 泛型函数不能与非泛型函数同名

   struct f2{};
   T f2<T>(T a); // 泛型函数与结构体不在同一命名空间，可同名

   struct f3<T>{};
   T f3<T>(T a); // error: 泛型函数与泛型结构体不可同名
   ```

5. 在一个翻译单元内，一个泛型函数只能有一个定义，泛型函数可以在首次声明时直接定义，也可以先声明、后定义。

   ```c
   T f1<T>(void) { // f1 在首次声明时直接定义
     T t;
     return t;
   }

   T f1<T>(void) { // error: f1 只能有一个定义
     T t1, t2;
     return t1;
   }

   U f2<U>(U a);
   U f2<U>(U a) { // f2 先声明后定义
     return a;
   }
   ```

6. 在一个翻译单元内，一个泛型函数允许有多个声明，只要这些声明之间是等价的。同名的两个泛型函数的声明是等价的，当满足以下条件时：

   - 他们要么都是`_Safe`修饰的，要么都是`_Unsafe`修饰或无显式`_Safe/_Unsafe`修饰的；
   - 他们要么都有`constexpr`修饰，要么都没有`constexpr`修饰；
   - 他们的泛型形参列表是等价的；
   - 将对应的泛型形参视为同一形参后，返回类型和函数形参类型满足普通函数声明的类型兼容规则。

   对于两个泛型形参列表，当满足以下条件时，他们是等价的：

   1. 他们包含相同数量的泛型形参；
   2. 他们在相同位置上的泛型形参等价。

   对于两个泛型形参，当满足以下条件时，他们是等价的：

   1. 他们属于相同的泛型形参种类；
   2. 如果他们是常量泛型形参，则他们的类型要求是等价的。当比较两个常量泛型形参的类型时，要先将两个泛型形参列表中位于相同位置的类型泛型形参视为同一类型。

   ```c
   T f1<T>(T value);
   R f1<R>(R value); // ok
   U f1<U>(U value) { // ok
     return value;
   }

   void f2<T>(T value);
   void f2<T, U>(T value); // error: 泛型形参列表不等价

   T f3<T>(T value);
   U f3<U>(int value); // error: 函数形参类型不满足类型兼容规则

   T f4<T>(T value);
   int f4<T>(T value); // error: 返回类型不满足类型兼容规则

   _Safe void f5<T>(T t);
   _Unsafe void f5<T>(T t); // error: 安全修饰符不同

   void f6<T>(void);
   _Safe void f6<T>(void); // error: 安全修饰符不同
   ```

##### 2.2.1.2. 泛型结构体和联合体

1. 声明或定义结构体或联合体时，在结构体或联合体名称之后添加`<>`包裹的泛型形参列表，即可声明或定义泛型结构体或泛型联合体。
   泛型结构体和泛型联合体声明与定义的具体语法如下：

   ```
   struct-or-union-specifier :
       ....
       struct-or-union _identifier < generic-parameter-list > { struct-declaration-list }
       struct-or-union _identifier < generic-parameter-list >
   ```

   ```c
   struct S1<T>; // 声明泛型结构体 S1，有一个类型泛型形参 T
   union U1<T1, T2>; // 声明泛型联合体 U1，有两个类型泛型形参 T1 和 T2
   struct S3<T, int N> { // 声明并定义泛型结构体 S3，有一个类型泛型形参 T 和一个常量泛型形参 N
     T a;
     int b[N];
   };
   ```

   泛型结构体和泛型联合体的泛型形参遵循[前述泛型形参规则](#2211-泛型函数)。
   在泛型形参列表之外，这些泛型形参在该结构体或联合体的成员声明中可见。

   ```c
   struct Array<T, T N> { // T 和 N 在成员声明中可见
     T a;
     T b[N];
   };
   ```

2. 泛型结构体和泛型联合体只能声明或定义在文件作用域。

   ```c
   void f1(void) {
     struct S6<T>; // error: 在非文件作用域声明泛型结构体
   }
   ```

3. 声明或定义泛型结构体或泛型联合体时，只能声明或定义该泛型类型本身，不能同时声明变量。

   ```c
   struct S<T> {
     T a;
   } s1; // error: 不能在定义泛型结构体时同时声明变量 s1
   ```

4. 在一个翻译单元内，泛型结构体或泛型联合体不能与非泛型结构体或非泛型联合体同名。

   ```c
   struct S {};
   struct S<T>; // error: 泛型结构体不能与非泛型结构体同名
   ```

5. 在一个翻译单元内，一个泛型结构体或泛型联合体只能有一个定义，泛型结构体或泛型联合体可以在首次声明时直接定义，也可以先声明、后定义。

   ```c
   struct S1<T> { // 在首次声明时直接定义泛型结构体 S1
     T value;
   };

   struct S1<U> { // error: S1 只能有一个定义
     U value;
   };

   struct S2<T1, T2>;
   struct S2<T1, T2> { // S2 先声明后定义
     T1 a;
     T2 b;
   };
   ```

6. 在一个翻译单元内，一个泛型结构体或泛型联合体允许有多个声明，只要这些声明之间是等价的。同名的两个泛型结构体或泛型联合体的声明是等价的，当他们均声明结构体或者均声明联合体，并且他们的泛型形参列表是等价的。

   ```c
   struct S1<T>;
   struct S1<U>; // ok
   struct S1<R> { // ok
     R value;
   };

   struct S2<T>;
   struct S2<T, U>; // error: 泛型形参列表不等价

   struct S3<T, int N>;
   struct S3<T, unsigned N>; // error: 对应的常量泛型形参类型不同

   struct S4<T>;
   union S4<T>; // error: 声明的类型种类不同

   struct S5<T1, T2, T1 N>;
   struct S5<T3, T4, T3 M>; // ok, T1 与 T3 对应，第三个泛型形参的类型等价

   struct S6<T1, T2, T1 N>;
   struct S6<T3, T4, T4 M>; // error: T1 与 T4 不对应，第三个泛型形参的类型不等价
   ```

##### 2.2.1.3. 泛型类型别名

1. 在声明类型别名时，在类型别名名称之后添加由`<>`包裹的泛型形参列表，即可将该类型别名声明为泛型类型别名。泛型类型别名声明的具体语法如下：

   ```text
   generic-type-alias-declaration :
     typedef identifier < generic-parameter-list > = type-name ;
   ```

   ```c
   typedef T1<T> = T *; // 声明泛型类型别名 T1，有一个类型泛型形参 T
   typedef T2<T, int N> = T[N]; // 声明泛型类型别名 T2，有一个类型泛型形参 T 和常量泛型形参 N
   ```

   泛型类型别名的泛型形参遵循[前述泛型形参规则](#2211-泛型函数)。
   在泛型形参列表之外，这些泛型形参在该类型别名所表示的类型中可见。

   ```c
   typedef T1<T, int N> = T[N]; // T 和 N 在该类型别名所表示的类型 T[N] 中可见
   ```

2. 泛型类型别名只能声明在文件作用域。

   ```c
   void f() {
     typedef Type1<T> = T; //error: 在非文件作用域声明泛型类型别名
     typedef Type2<T1> = T1<T>; //error: 在非文件作用域声明泛型类型别名
   }
   ```

#### 2.2.2. 泛型的使用

##### 2.2.2.1. 泛型函数

1. 泛型函数的使用包含**函数调用**和**取函数地址**，共两种使用方式。
   调用泛型函数时，需要在函数名和`(`之间添加由`<>`包裹的**泛型实参列表**。取泛型函数地址时，需要在函数名后添加由`<>`包裹的泛型实参列表。
   泛型函数使用的具体语法如下：

   ```text
   primary-expression :
     ....
     identifier
     identifier < generic-argument-list >

   postfix-expression :
     ....
     postfix-expression ( argument-expression-list_opt )
   ```

   ```c
   T f1<T>(T a) {
     return a;
   }

   void f2(void) {
     int a = f1<int>(1); // 调用泛型函数 f1
     a = f1(1); // error: 未指定泛型实参
     int (*b)(int) = &f1<int>; // 取函数 f1 的地址
     b = f1<int>; // 取函数 f1 的地址
     b = f1; // error: 未指定泛型实参
     int c = b(2);
   }
   ```

   其中，泛型实参列表由一个或多个**泛型实参**组成，多个泛型实参之间使用逗号`,`分隔。
   毕昇 C 支持两种泛型实参，即类型泛型实参和常量泛型实参。类型泛型实参由类型名指定，常量泛型实参由常量表达式指定。
   泛型实参列表及泛型实参的具体语法如下：

   ```text
   generic-argument-list :
     generic-argument
     generic-argument-list , generic-argument

   generic-argument :
     type-name
     constant-expression
   ```

   ```c
   constexpr int a = 1;
   constexpr int f1(void) { return 1; }

   void f2<T, int N>(void);

   void test(void) {
     f2<int, 4>();       // int 是类型泛型实参，4 是常量泛型实参
     f2<int *, a>();     // int * 是类型泛型实参，a 是常量泛型实参
     f2<double, f1()>(); // double 是类型泛型实参，f1() 是常量泛型实参
   }
   ```

   对于泛型实参列表和泛型实参，还有以下规则：
   1. 在常量泛型实参中，未用小括号`()`括起的`>`会被解析为泛型实参子句的结束符，不能作为大于运算符使用。如果常量表达式中包含`>`运算符，必须使用小括号将该表达式括起。
   2. 泛型实参列表中的泛型实参按书写顺序依次对应泛型形参列表中的泛型形参。
   3. 泛型实参列表中的泛型实参数量必须与对应的泛型形参列表中的泛型形参数量相同。
   4. 泛型实参的种类必须与对应泛型形参的种类一致：类型泛型实参对应类型泛型形参，常量泛型实参对应常量泛型形参，否则该泛型实参不合法。
   5. 常量泛型实参必须是整数类型的常量表达式，且隐式转换为对应常量泛型形参的类型时，实参的值必须在该类型的表示范围内。

   ```c
   void f1<int N>(void);

   void test1(void) {
     f1<(3 > 2)>(); // ok, 使用小括号将包含 > 运算符的表达式括起
     f1<3 > 2>(); // error: 未用小括号括起大于号
   }

   void f2<T, int N>(void);

   void test2(void) {
     f2<int, 2>(); // ok
     f2(); // error: 未指定泛型实参
     f2<>(); // error: 泛型实参列表不能为空
     f2<int>(); // error: 未指定全部泛型实参
     f2<int, 2, 3>(); // error: 泛型实参数量超过泛型形参数量
   }

   void f3<int N, T>(void);

   void test3(void) {
     f3<2, int>(); // ok, int 对应 T，2对应 N
     f3<int, 2>(); // error: 实参种类与形参种类不对应
   }

   void f4<unsigned int N>(void) {}

   void test4(void) {
     f4<0>();   // ok: 实参的值在 unsigned int 的表示范围内
     f4<-1>();  // error: 实参的值超出 unsigned int 的表示范围
     f4<1.0>(); // error: 实参不是整数类型的常量表达式
   }
   ```

2. 使用泛型函数时，传入全部泛型实参且泛型实参与对应的泛型形参匹配后，会触发泛型函数的**实例化**。
   泛型实例化是指根据已经确定的泛型实参替换对应的泛型形参形成泛型函数实例或泛型类型实例的过程。同一个泛型声明及同一组泛型实参唯一确定一个泛型实例。
   对于泛型实例化，有以下通用规则：
   1. 毕昇 C 不支持泛型的显式实例化，仅支持在使用处触发泛型的隐式实例化。
   2. 发生泛型实例化时，先实例化其声明；如果在泛型实例的使用处需要其定义，则也会实例化对应的泛型定义。
      对于泛型函数，当前仅在`sizeof`、`typeof`等非求值上下文内不实例化泛型函数定义。
   3. 实例化泛型声明或定义时，由泛型实参确定的类型、声明和表达式必须合法；若不合法，则相应的实例化失败。
   4. 泛型实例化可递归进行，在实例化泛型定义时，若其中使用到了其他泛型实例，则这些泛型实例也会被实例化，这些泛型实例的实例化仍遵循前述规则。
   5. 泛型递归实例化的总深度上限由实现定义，无限递归实例化的结果未定义。

   ```c
   int f1<T>(T a) {
     return *a;
   }

   void test1(void) {
     int a = 1;
     unsigned long size1 = sizeof(f1<int>(0)); // 只实例化 f1<int> 的声明
     unsigned long size2 = sizeof(&f1<double>); // 只实例化 f1<double> 的声明
     int b = f1<int *>(&a); // ok, 实例化 f1<int *> 的定义
     b = f1<int>(a); // error: 实例化 f1<int> 的定义时，int 类型的值不能解引用，实例化失败
     int (*c)(int *) = &f1<int *>; // ok, 实例化 f1<int *> 的定义
     int (*d)(double) = &f1<double>; // error: 实例化 f1<double> 的定义时，double 类型的值不能解引用
   }

   T f2<T>(T a) {
     return a;
   }

   T f3<T>(T a) {
     return f2<T>(a);
   }

   int test2(void) {
     return f3<int>(1); // 依次实例化 f3<int> 和 f2<int> 的定义
   }

   int f4<int N>(void) {
     return f4<N + 1>();
   }

   int test3(void) {
     return f4<0>(); // 无限递归实例化，结果未定义
   }
   ```

##### 2.2.2.2. 泛型结构体和联合体

1. 将泛型结构体或联合体作为类型使用时，在其名称后添加由`<>`包裹的泛型实参列表，得到泛型结构体或联合体的类型实例。
   泛型结构体和联合体使用的具体语法如下：

   ```text
   struct-or-union-specifier :
     ....
     struct-or-union identifier < generic-argument-list >
   ```

   ```c
   struct S<T, int N> {
     T a[N];
   };

   union U<T> {
     T a;
     int b;
   };

   void test(void) {
     struct S<int, 4> s1 = {{1, 2, 3, 4}}; // 声明对象
     union U<double> u1 = {.a = 1.0}; // 声明对象
   }
   ```

   泛型结构体和联合体的泛型实参遵循[前述泛型实参规则](#2221-泛型函数)。

   ```c
   struct S<T, int N> {
     T a[N];
   };

   struct S<int, (3 > 2)> s1; // ok, 常量实参中的 > 运算符用小括号括起
   struct S<int, 3 > 2> s2; // error: 未用小括号括起大于号
   struct S<int, 4> s3; // ok, 实参按顺序对应类型形参和常量形参
   struct S<int> s4; // error: 泛型实参数量不足
   struct S<int, 4, 5> s5; // error: 泛型实参数量过多
   struct S<4, int> s6; // error: 泛型实参和形参的种类不对应
   struct S<> s7; // error: 泛型实参列表不能为空
   struct S s8; // error: 未指定泛型实参
   ```

2. 泛型结构体和联合体的实例化遵循[前述通用规则](#2221-泛型函数)。指定全部泛型实参后，先形成相应的类型实例；当使用处要求完整类型时，再实例化其定义。是否要求完整类型，遵循普通结构体或联合体类型的规则。

   ```c
   struct S1<T>;
   union U1<T>;


   void test1(void) {
     struct S1<int> *sp; // 不要求完整类型，只实例化声明
     union U1<double> *up; // 不要求完整类型，只实例化声明
     struct S1<int> s; // error: 声明对象要求完整类型，但泛型结构体没有定义
     union U1<double> u; // error: 声明对象要求完整类型，但泛型联合体没有定义
   }

   struct S2<T> {
     T value;
   };

   union U2<T> {
     T value;
   };

   void test2(void) {
     struct S2<int> *sp; // 不要求完整类型，只实例化声明
     union U2<int> *up; // 不要求完整类型，只实例化声明
     struct S2<int> s; // 实例化 S2<int> 的定义
     union U2<double> u; // 实例化 U2<double> 的定义
   }
   ```

##### 2.2.2.3. 泛型类型别名

1. 将泛型类型别名作为类型使用时，在别名名称后添加由`<>`包裹的泛型实参列表。泛型类型别名使用的具体语法如下：

   ```text
   typedef-name :
     ....
     identifier < generic-argument-list >
   ```

   ```c
   typedef T1<T> = T *;
   typedef T2<T, int N> = T[N];

   void test(void) {
     int a = 1;
     T1<int> p = &a; // T1<int> 表示 int * 类型
     T2<int, 4> b = {1, 2, 3, 4}; // T2<int, 4> 表示 int[4] 类型
     unsigned long c = sizeof(T2<int, 4>); // 在需要类型名的表达式中使用
   }
   ```

   泛型类型别名的泛型实参遵循[前述泛型实参规则](#2221-泛型函数)。

   ```c
   typedef T1<T> = T *;
   typedef T2<T, int N> = T[N];

   void test(void) {
     T1<int> p1; // ok
     T1 p2; // error: 未指定泛型实参
     T2<int> a; // error: 未指定全部泛型实参
     T2<int, 4, 5> b; // error: 泛型实参数量过多
     T2<4, int> c; // error: 泛型实参和形参的种类不对应
   }
   ```

2. 泛型类型别名的实例化遵循[前述通用规则](#2221-泛型函数)。指定全部泛型实参后，实例化泛型类型别名的声明，确定该别名表示的类型。

   ```c
   typedef T1<T> = T[2];

   void test(void) {
     T1<int> a; // ok, 实例化 T3<int> 的声明，得到 int[2] 类型
     T1<void> b; // error: void[2] 不是合法类型，实例化失败
   }
   ```

### 2.3. 常量计算

#### 2.3.1. constexpr

##### 2.3.1.1. 概述

在 C 语言中，虽然有 `const` 关键字可以表示变量只读，但它并**不能保证值在编译期间就确定**。为了明确表示“这个值必须在编译时就能计算出来”，我们引入了 `constexpr` 关键字。它既可以用于定义**编译时常量**，也可以用于定义**在编译阶段就能执行的函数**，从而支持更强的类型检查和泛型能力。

定义“编译时计算”的类型：
bool,char(signed char, unsigned char), 整数类型（包括 int 以及被 short/signed/unsigned/long/long long 等修饰的 int 类型，不包括 enum 类型），以及这些类型的别名。

定义“常量计算”上下文：凡是毕昇C要求表达式在编译时求值的位置，都属于“常量计算”上下文，constexpr 修饰的变量和 constexpr 函数调用都可以用在这些位置。常见场景包括：
- `_Static_assert` 的条件表达式
- 定长数组的数组长度
- 初始化其它 constexpr 常量
- 常量泛型的实参
- 全局变量、静态变量的初始化表达式
- switch 语句的 case 标签
- 枚举常量的初始值
- 结构体位域的宽度
- _Alignas 的对齐值

下面举例说明什么是“常量计算”上下文。
```c
void bar<int N>(){}

constexpr int foo() {
    return 5;
}

int main() {
    constexpr int a = 5;

    //可以用于常量泛型的实参
    bar<a>();
    bar<foo()>();

    //可以用于定义定长数组
    int arr1[a] = {0};
    int arr2[foo()] = {0};

    //可以用于初始化其它 constexpr 常量
    constexpr int b = a;
    constexpr int c = foo();

    //可以用于 static_assert 中
    _Static_assert(a == 5, "fail");
    _Static_assert(foo() == 5, "fail");

    //可以用于 case 标签、枚举常量、位域宽度和 _Alignas
    switch (a) { case 5: break; default: break; }
    enum LocalE { E1 = a };
    struct LocalS { int bit : a; };
    constexpr int align = 8;
    _Alignas(align) int v;

    return 0;
}
```

##### 2.3.1.2. 使用规则

###### constexpr 修饰变量

1. constexpr 可以修饰一个常量定义，且必须在定义时被初始化，否则要报错
```c
constexpr int a = 5;
constexpr int b; //error: constexpr variable 'b' must be initialized by a constant expression
```
2. constexpr 修饰的常量在定义之后，不可被修改
```c
constexpr int a = 5;
a = 10; //error: redefinition of 'a' with a different type: 'int' vs 'const int'
```
3. constexpr 修饰常量的类型只能是上述“编译时计算”的类型，不能是浮点数、指针类型。
```c
constexpr float a = 5.0; // error

constexpr int b = 1;
constexpr int* ptr = &g; // error

int foo();
constexpr int (*fp)() = foo; // error
```
4. constexpr 修饰的常量的初始化表达式必须可以在编译时求值，否则要报错。可编译时求值的常量表达式可以是：
- 字面量
- constexpr 修饰的常量
- sizeof,_Alignof 表达式
- 以可编译时求值的常量表达式作为实参，调用 constexpr 函数
- 由以下运算符组合起来的常量表达式，也是常量表达式（其中的 & 表示按位与）：+,-,*,/,%,>,<,==,!=,<=,>=,&,|,^,~,!,&&,||,<<,>>,?:
- 强制类型转换表达式，如 (int)、(unsigned char)、(long) 等，但是不允许涉及指针类型的强制类型转换

举例说明：
```c
constexpr int v1 = 10; // 字面量
constexpr int v2 = v1;  // constexpr 修饰的常量
constexpr int v3 = sizeof(int); // sizeof
constexpr int v4 = _Alignof(int); // _Alignof

// 调用 constexpr 函数
constexpr int foo(int a) { return 5; };
constexpr int v5 = foo(10);

constexpr int v6 = 1 == 1.0; // 常量表达式的运算结果
constexpr int v7 = (int)1.9; // 强转，c 的值为 1
constexpr int v8 = (float)1; // 强转，d 的值为 1

constexpr int a = 0;
constexpr int v9 = (int)(long)&a; // error，不允许涉及指针类型的强制类型转换
```

如果常量表达式在求值过程中出现未定义行为，那么它也不是可编译时求值的常量表达式：
- 除数为 0 的除法或取模运算
- 有符号整数溢出
- 移位位数大于等于操作数类型的宽度，或移位位数为负数
- 数组下标越界，例如对字符串字面量使用越界的下标
- 浮点数除以 0

```c
constexpr int a = 1 / 0;              //error: division by zero
constexpr int b = 1 % 0;              //error: division by zero
constexpr int c = 2147483647 + 1;     //error: value 2147483648 is outside the range of representable values of type 'int'
constexpr int d = 1 << 40;            //error（同时给出 shift count >= width of type 告警）
constexpr int e2 = 1 << -1;           //error: negative shift count -1
constexpr char f = "ab"[5];           //error: cannot refer to element 5 of array of 3 elements in a constant expression
constexpr int g2 = (int)(1.0 / 0.0);  //error: division by zero
```

需要说明的是，只有当求值过程真正执行到该运算时才会报错。短路求值（&&、||）和 ?: 中没有被选中的分支不会被求值，因此其中即使包含未定义行为也不会报错：

```c
constexpr int x = 0 && (1 / 0);     //ok，&& 的右操作数不会被求值
constexpr int y = 0 ? (1 / 0) : 5;  //ok，?: 中没有被选中的分支不会被求值
```

相比于 const 变量，constexpr 变量：
1. 必须初始化
2. 只能修饰“编译时计算”类型
3. 可以用作常量表达式

其他规则与 const 变量相同。constexpr 变量的存储期和链接性(storage duration 与 linkage)与同作用域的 const 变量相同。

###### constexpr 修饰函数

1. constexpr 可以修饰一个函数声明或者定义，但必须保证声明和定义中同时有 constexpr 修饰或都没有 constexpr 修饰，否则会导致编译错误
```c
constexpr int foo();
constexpr int foo() {
    return 5;
}
```
2. constexpr 修饰的函数，参数和返回类型，只能是上述“编译时计算”的类型
```c
constexpr void foo(); //error: BSC constexpr function does not support type 'void'
```
3. constexpr 可以修饰泛型函数
```c
constexpr int foo<T>();
```
4. constexpr 函数体内的所有语句，都是编译期可求值的
- constexpr 函数体内不允许定义 static 变量
- constexpr 函数体内不允许调用非 constexpr 函数
- constexpr 函数体内不允许访问外部的非 constexpr 变量
- constexpr 函数体内不允许内嵌汇编
- constexpr 函数体内允许定义局部变量，但(1)这些变量只能是“编译时计算”的类型；(2)这些变量在函数体内不可被修改（赋值、自增等）
```c
constexpr int foo(int n) {
    int s = 0;
    s = 1; //error
    return s;
}

constexpr int bar(int n) {
    int s = n + 1;
    return s * 2;   //ok，只读取局部变量的值
}
```
- constexpr 函数体内支持 if 语句、constexpr if 语句、switch 语句，也支持递归调用
```c
constexpr int fib(int n) {
    if (n == 0 || n == 1) return n;
    return fib(n - 1) + fib(n - 2); //ok，支持递归
}

_Static_assert(fib(10) == 55, "fail");
```
- constexpr 函数体内不支持 for、while、do-while 循环语句，也不支持 goto 语句
```c
constexpr int foo(int n) {
    while (n > 0) { //error: statement not allowed in constexpr function
        n--;
    }
    return n;
}

constexpr int bar(int n) {
    goto Label; //error
Label:
    return n;
}
```

5. 在非“常量计算”的上下文中，constexpr 修饰的函数可以当作普通函数使用，实参不需要是常量，返回值也不需要是常量。在“常量计算”的上下文中，实参和返回值都要求是常量表达式，否则会报错
```c
constexpr int foo(int a) {
    return 5;
};

int a = 10;
constexpr int b = foo(a);// error: constexpr variable 'b' must be initialized by a constant expression
int c = foo(a);//ok，foo 函数处于非“常量计算“上下文中
int main(){
    int a = 10;
    constexpr int b = foo(a);// error: constexpr variable 'b' must be initialized by a constant expression
    int c = foo(a);//ok，foo 函数处于非“常量计算“上下文中
    return 0;
}
```
6. constexpr 可以修饰成员函数，包括实例成员函数和静态成员函数
```c
//实例成员函数，参数可以使用 This this (This 必须是“编译时计算”类型)
constexpr int int::foo(This this) {
  return this+1;
}

//This* this 不属于编译时计算类型，以下形式报错
constexpr int int::foo1(This* this) { //error
    return 5;
}

//静态成员函数
constexpr int int::foo2() {
    return 5;
}

int main() {
    constexpr int c = int::foo2();//ok，可编译期求值
    return 0;
}
```
7. constexpr 不允许修饰 _Async 函数
8. constexpr 不允许支持变长参数
9. 函数的形参不能用 constexpr 修饰
```c
int foo1(constexpr int a) { //error
    return 5;
}

constexpr int foo2(constexpr int a) { //error
    return 5;
}
```

#### 2.3.2. type trait

type trait 可以看作是一个编译期计算返回值的 constexpr 函数。
BSC标准库中提供了一系列 type trait 泛型函数，使用时需要导入头文件 bsc_type_traits.hbs

目前实现的 type trait 函数有：
```c
// 判断类型的分类
constexpr bool is_integral<T>();
constexpr bool is_floating_point<T>();
constexpr bool is_pointer<T>();
constexpr bool is_function<T>();
constexpr bool is_array<T>();
constexpr bool is_struct<T>();
constexpr bool is_union<T>();
constexpr bool is_enum<T>();
constexpr bool is_void<T>();
//判断类型的属性
constexpr bool is_signed<T>();
constexpr bool is_unsigned<T>();
constexpr bool is_const<T>();
constexpr bool is_volatile<T>();
constexpr bool is_move_semantic<T>();
constexpr bool is_owned_pointer<T>();
constexpr bool is_owned_struct<T>();
constexpr bool is_borrow<T>();
constexpr bool is_immut_borrow<T>();
constexpr bool is_mut_borrow<T>();
constexpr bool is_trivial_data<T>();
constexpr bool is_nullable<T>();
constexpr bool is_arrayelem<T>();
constexpr size_t rank<T>();
constexpr size_t extent<T, size_t N>();
//判断类型的关系
constexpr bool is_same<T1, T2>();
constexpr bool is_convertible<From, To>();
```
针对其中一些作出说明和举例：
```c
constexpr bool is_move_semantic<T>(); //判断类型 T 是否是 move 语义的类型
// 我们认为具有 move 语义的类型包括：
//   1. owned指针类型
//   2. _Owned struct类型
//   3. 含有 move 语义字段的结构体类型
is_move_semantic<int *_Owned>() == true;
_Owned struct S {};
is_move_semantic<S>() == true;
struct S1 { int a; };
struct S2 { int *_Owned p; };
is_move_semantic<struct S1>() == false;
is_move_semantic<struct S2>() == true;
// 不完整的结构体的 move 语义无意义，报错
struct I;
is_move_semantic<struct I>(); // error: incomplete type 'struct I' used in type trait expression

constexpr bool is_trivial_data<T>(); // 判断类型 T 是否是平凡数据类型
// 我们认为平凡数据类型是不包含以下内容的类型：
//   1. 裸指针、_Owned 指针、_Borrow 指针
//   2. _Owned 结构体
is_trivial_data<int *_Owned>() == false;
_Owned struct S {};
is_trivial_data<S>() == false;
struct S1 { int a; };
struct S2 { int *_Owned p; };
struct S3 { int *_Borrow p; };
struct S4 { int * p; };
is_trivial_data<struct S1>() == true;
is_trivial_data<struct S2>() == false;
is_trivial_data<struct S3>() == false;
is_trivial_data<struct S4>() == false;
// 不完整的结构体的是否是平凡数据无意义，报错
struct I;
is_trivial_data<struct I>(); // error: incomplete type 'struct I' used in type trait expression

constexpr size_t rank<T>(); //可用于计算数组的维数，如
rank<int>() == 0;
rank<int[5]>() == 1;
rank<int[5][5]>() == 2;

constexpr size_t extent<T, size_t N>();//可用于计算数组第 N 维元素的个数，如
extent<int[3],0>() == 3;
extent<int[3],1>() == 0;
extent<int[3][4],0>() == 3;
extent<int[3][4],1>() == 4;
extent<int[3][4],2>() == 0;

constexpr bool is_same<T1, T2>();//判断类型 T1，T2 是否一样，忽略类型别名

constexpr bool is_convertible<From, To>();//判断类型 From 是否可以隐式转换为类型 To，如
is_convertible<int, float>() == true;
is_convertible<int, const int>() == true;
is_convertible<int, volatile int>() == true;
is_convertible<int, signed>() == true;
is_convertible<int, void>() == false;
is_convertible<int, int*>() == false;
is_convertible<int, void*>() == false;
is_convertible<struct S, struct G>() == false;

constexpr bool is_nullable<T>(); // 判断类型 T 是否是 _Nullable 的指针类型
// 如果 T 不是指针类型，返回 false
// 如果 T 是指针类型，判断其空安全修饰是否为 _Nullable（包含默认修饰）：
//   - 裸指针默认 _Nullable → 返回 true
//   - _Owned/_Borrow 指针默认 _Nonnull → 返回 false
is_nullable<void>() == false;
is_nullable<int>() == false;
is_nullable<int *>() == true;
is_nullable<int *_Nullable>() == true;
is_nullable<int *_Nonnull>() == false;
is_nullable<int *_Owned>() == false;
is_nullable<int *_Owned _Nullable>() == true;
is_nullable<int *_Owned _Nonnull>() == false;
is_nullable<int *_Borrow>() == false;
is_nullable<int *_Borrow _Nullable>() == true;
is_nullable<int *_Borrow _Nonnull>() == false;

constexpr bool is_arrayelem<T>(); // 判断类型 T 是否是 _ArrayElem 修饰的指针类型
// 当且仅当 T 是 _Owned _ArrayElem 指针或 _Borrow _ArrayElem 指针时返回 true
is_arrayelem<void>() == false;
is_arrayelem<int>() == false;
is_arrayelem<int *>() == false;
is_arrayelem<int *_Nullable>() == false;
is_arrayelem<int *_Nonnull>() == false;
is_arrayelem<int *_Owned>() == false;
is_arrayelem<int *_Owned _ArrayElem>() == true;
is_arrayelem<int *_Owned _ArrayElem _Nullable>() == true;
is_arrayelem<int *_Owned _ArrayElem _Nonnull>() == true;
is_arrayelem<int *_Borrow>() == false;
is_arrayelem<int *_Borrow _ArrayElem>() == true;
is_arrayelem<int *_Borrow _ArrayElem _Nullable>() == true;
is_arrayelem<int *_Borrow _ArrayElem _Nonnull>() == true;
```

使用时就像普通泛型函数一样
```c
#include<stdio.h>
#include<bsc_type_traits.hbs>

int main() {
    printf("%d\n",is_integral<int>()); //expected result: 1
    printf("%d\n",is_integral<float>()); //expected result: 0
    return 0;
}
```

type trait 函数可以在泛型函数和泛型结构体的成员函数中使用
```c
#include<stdio.h>
#include<bsc_type_traits.hbs>

struct S<T> {};
void struct S<T>::foo(struct S<T>* this) {
    if (is_integral<T>()) {
        printf("integral\n");
    } else {
        printf("not integral\n");
    }
}

void bar<T>() {
    if (is_integral<T>()) {
        printf("integral\n");
    } else {
        printf("not integral\n");
    }
}

int main() {
    struct S<int> s1;
    struct S<float> s2;
    s1.foo(); //print "integral"
    s2.foo(); //print "not integral"
    bar<int>();  //print "integral"
    bar<float>(); //print "not integral"
    return 0;
}
```

type trait 函数也可用于静态断言中
```c
#include<bsc_type_traits.hbs>

int main() {
    _Static_assert(is_integral<int>() == true, "fail");
    _Static_assert(is_integral<float>() == false, "fail");
    return 0;
}
```

##### 2.3.2.1 __conditional 与 conditional 泛型类型别名

毕昇C语言引入了 `__conditional` 以支持类型层面的“分支逻辑”：

```c
int main() {
    __conditional(1, int, double) a = 1;   //等价于int a = 1;
    __conditional(0, int, double) b = 1.0; //等价于double b = 1.0;
    return 0;
}
```

`__conditional(C, T, F)` 是一个类型表达式，`C`是整数常量表达式，`T` 与 `F` 是类型表达式。当`C`非零时，`__conditional`指代`T`类型，否则指代`F`类型。

毕昇C也在 `bsc_conditional.hbs` 这一 BSC 标准库中提供了 conditional 泛型类型别名对其进行封装：
```c
// bsc_conditional.hbs
typedef conditional<int C, T, F> = __conditional(C, T, F);
```

使用 `conditional` 可以通过泛型的语法使用 `__conditional` 的类型分支功能：
```c
#include<bsc_conditional.hbs>  //使用conditional需要导入头文件
int main() {
    conditional<1, int, double> a = 1;   //等价于int a = 1;
    conditional<0, int, double> b = 1.0; //等价于double b = 1.0;
    return 0;
}
```

除了语法外，`conditional` 与 `__conditional` 语义上有以下区别：
* 对于 `conditional`，不论`C`的取值，编译器总是要求类型`T`与`F`都能够成功实例化。
* `__conditional`只要求被选中的分支能够成功实例化：当 `C` 非零时，实例化 `T`、不实例化 `F`；当 `C` 为零时，实例化 `F`、不实例化 `T`。未选中的分支不做任何语法或语义检查（但不能为空），编译器仅跳过其内容，因此即使未选中分支中包含未定义的名字或非法的类型表达式，也不会报错。

```c
#include <bsc_conditional.hbs>
typedef Owned<T> = T _Owned; // 函数指针不允许 _Owned 修饰，实例化会报错
typedef Identity1<T> = __conditional(1, T, Owned<T>);
typedef Identity2<T> = conditional<1, T, Owned<T>>;
void foo(void) {
  Identity1<void(*)(void)> a = nullptr; // ok, T 为函数指针时不会实例化 Owned<T>、不报错
  Identity2<void(*)(void)> b = nullptr; // error, 实例化 Owned<T> 时报错
}
```

使用conditional，不仅可以简化书写，可以在编译时根据条件选择不同的类型，避免了运行时的条件分支，提高代码的效率，以下是一个关于选择函数返回类型的使用案例：

定义一个泛型函数，它的返回值类型取决于泛型参数 T ，如果 T 是指针类型，则返回值类型仍然是 T ，否则，返回 T 的指针类型。

C++ 中需要借助泛型特化和 concept 来实现：
```cpp
// T 是指针类型时，std::is_pointer_v<T> == true，匹配该版本:
template<typename T> requires std::is_pointer_v<T>
T foo() { ... }

// T 不是指针类型时，匹配该版本:
template<typename T>
T* foo() { ... }
```

在 BSC 中，我们可以借助 conditional 很方便地实现这样的功能，相比C++更加方便易用：
```c
typedef PointerType<T> = conditional<is_pointer<T>(), T, T*>;

PointerType<T> foo<T>() { ... }
```

#### 2.3.3. constexpr if

##### 2.3.3.1. 概述

以 if constexpr 开头的语句被称为 constexpr if 语句，允许用户使用 constexpr 表达式作为 if 语句的条件，保证条件是编译时计算的常量，使得编译器在编译时就能够做分支判断，并对 false 分支进行死代码消除，减少运行时开销。

constexpr if 语句与普通 if 语句的区别在于，cond 条件表达式之前使用 constexpr 关键字进行修饰，即：
```c
if constexpr (<cond>) {
    <then-statement>
} else {
    <else-statement>
}
```

我们以计算阶乘为例来认识 constexpr if，先写出一个不使用 constexpr if 的版本来计算阶乘：
```c
int factorial(int n) {
    return (n == 1) ? 1 : n * factorial(n - 1);
}

int main() {
    printf("%d", factorial(5));
    return 0;
}
```
由于 BSC 不支持泛型特化的功能，故想要实现阶乘只能使用普通函数，在运行期进行求值。使用 constexpr if，我们可以实现类似于泛型特化的功能，实现编译期计算阶乘结果。
```c
constexpr int factorial<int N>() {
    if constexpr (N == 1) {
        return 1;
    } else {
        return N * factorial<N - 1>();
    }
}

int main() {
    _Static_assert(factorial<5>() == 120, "fail");
    return 0;
}
```

##### 2.3.3.2. 用法

constexpr if 语句中的 cond 表达式在使用时需要满足以下约束：
1. cond 表达式必须是可编译时求值的常量表达式；
2. cond 表达式的类型必须是可以隐式转换为 bool 的类型，包括 bool、整型和 char。
例如：
```c
int foo1() {
    return 5;
}

constexpr int foo2(int a) {
    return a;
}

int main() {
    int a = 1;
    if constexpr(5.0) { //error: BSC constexpr if condition expression does not support type 'double'
        a = 6;
    }
    if constexpr(a) {  //error: constexpr if condition is not a constant expression
        a = 6;
    }
    if constexpr(foo1()) {  //error: constexpr if condition is not a constant expression
        a = 6;
    }
    if constexpr(foo2(a)) {  //error: constexpr if condition is not a constant expression
        a = 6;
    }
    return 0;
}
```

constexpr if 语句中，因为条件表达式是编译时计算的常量表达式，求值为 false 的分支会被定义为 “discarded statement”，会在编译期作为死代码被消除。源源变换时 discarded statement 会被去除。
例如：
```c
if constexpr (<cond>) {  //如果<cond>的值为true
    <true-statement>
} else {
    <false-statement>  //那么else分支内的语句成为discarded statement，会在编译期作为死代码被消除
}
```

对于 discarded statement，有如下规则：
1. 在非泛型上下文内，discarded statement 仍然需要做完整的语法语义检查（包括安全区的规则检查）。毕昇C的内存安全检查（所有权、借用、空指针、初始化）则不会执行。
2. 在泛型上下文内，discarded statement 不会被实例化，也就不会进行实例化之后的语义检查。
例如：
```c
#include <stdio.h>
#include <bsc_type_traits.hbs>

void foo<T>(T a) {
    if constexpr (is_pointer<T>()) {
    //如果T不是指针，实例化的时候，下面这个block会被当作死代码，不会被实例化，也就不会进行实例化之后的语义检查
        printf("T is pointer\n");
        void* p = (void*) a;
    } else {
        printf("T is a generic case\n");
    }
}

int main() {
    int b = 5;
    foo<int>(5);
    foo<int*>(&b);
    return 0;
}
```

泛型中定义的 `_Static_assert` 不会在泛型定义时因为条件为假而报错，而是在泛型定义实例化时才检查。因此，如果 `_Static_assert` 所在的泛型定义没有被实例化，或是在实例化时属于 discarded statement，那么它不会被检查。

```c
#include <bsc_type_traits.hbs>

T foo<T>(T v) {
    if constexpr (is_integral<T>()) {
        return v + 1;
    } else {
        // 条件不依赖T的_Static_assert在泛型函数定义时不检查；实例化为int时该分支被丢弃，因此不会报错
        _Static_assert(0, "invalid type");
    }
}

int main() {
    return foo<int>(1);
}
```

此外，`if constexpr` 下对于 `goto` 的使用还有以下限制：如果有 `goto` 跳转的目标是 `if constexpr` 的其中一个分支，那么这条 `goto` 语句必须在这个分支内，即不允许从 `if constexpr` 外部或另一分支跳转到当前分支。允许从 `if constexpr` 其中一个分支内使用 `goto` 跳转到 `if constexpr` 外。以上规则同时适用于泛型与非泛型上下文。
```c
void f1(void) {
    if constexpr (1) {
        goto L; // error，goto 从 taken 分支跳入 discarded 分支，报错
    } else {
L:      ;
    }
}

void f2(void) {
    if constexpr (1) {
        goto L; // ok，goto 与 label 在同一个分支内
L:      ;
    } else {
    }
}

void f3(void) {
    if constexpr (1) {
        goto L; // ok，label 在 if constexpr 之外，允许跳转
    } else {
    }
L:  ;
}

void f4<int N>(void) {
    if constexpr (N == 1) {
        goto L; // error。即使泛型上下文中该分支在某次实例化时被丢弃，泛型定义处依然报错
    } else {
L:      ;
    }
}
```

### 2.4. _Trait ⚠️

> ⚠️ 警告
>
> _Trait 目前是一个低优先级特性，可能存在错误和未定义的行为，请谨慎使用。

#### 2.4.1. 概述

_Trait 是一种定义行为的方式，它类似于其它语言中的接口或抽象类，目的是定义一个实现某些目的所必须的行为集合。_Trait 定义了一组方法签名，这些方法可以被多个结构体、枚举体或内置类型共享。主要作用是为了实现代码的复用和抽象，从而提高代码的可维护性和可扩展性。

#### 2.4.2. 语法规则

毕昇 C 引入关键字 `_Trait` 与 `_Impl`，通过关键字 `_Trait` 来定义，通过 `_Impl` 可以为一个类型实现一个或多个 _Trait。下面通过一些代码示例来了解 _Trait 的使用方法。

##### 2.4.2.1. _Trait 的定义

**语法：**

```c
_Trait TraitName {
  // 定义 _Trait 中的方法签名
};
```

其中，`TraitName` 是 _Trait 的名称，后面跟着一对花括号，里面可以定义一些方法的签名。_Trait 中定义的方法不支持默认实现，必须由实现该 _Trait 的类型提供具体实现。下面我们来看一个简单的例子：

```c
_Trait T {
    void doSomeThing1(This* this);
    void doSomeThing2(This* this);
};
```

**规则：**

1. _Trait 定义只能出现在 top-level

```c
void test() {
    _Trait T {}; //不能在函数体中定义 _Trait. error: _Trait is only allowed to be defined at top-level
}

struct MyStruct {
    _Trait T {}; //不能在结构体中定义 _Trait. error: _Trait is only allowed to be defined at top-level
};
```

2. _Trait 内要求函数首个入参且只有首个入参类型为 `This` 指针，命名为 `this`; `This` 指代实现了 _Trait 的具体类型

```c
_Trait T {
    void doSomeThing1(This* this); // ok
    void doSomeThing2(This* a); // error: the first parameter of _Trait member function must be 'This* this'
    void doSomeThing3(int a, This* this); // error: the first parameter of _Trait member function must be 'This* this'
};
```

3. _Trait 内只允许声明函数

```c
_Trait T {
    void doSomeThing1(This* this) { // error: expected member name or ';' after declaration specifiers
    }
};
```

4. _Trait 内可以没有方法签名

```c
_Trait T {}; // ok
```

5. 不允许给 _Trait 类型扩展成员函数

```c
void _Trait T::getArea(_Trait T* this) { // error: cannot combine with previous 'void' declaration specifier
	...
}
```

##### 2.4.2.2. 实现 _Trait

**语法：**

```c
_Impl <_Trait> for <type>;
```

我们可以通过 `_Impl` 关键字来为一个类型实现一个 _Trait。直观的，我们来看一个简单的例子：

```c
_Trait T {
    void f(This* this);
};

struct S {};
void struct S::f(struct S* this);
void int::f(int* this);

_Impl _Trait T for int;
_Impl _Trait T for struct S;
```

**规则：**

1. 在 _Impl 语句之前，一定存在 `<_Trait>` 和 `<type>` 的定义
2. 在 _Impl 语句之前，`<type>` 必须已经声明并实现 `<_Trait>` 中所有成员函数

```c
_Trait T {
    int f1(This* this);
    int f2(This* this);
};

struct S{};

int struct S::f1(struct S* this);
//_Impl _Trait T for struct S; // error: function 'f1' in '_Trait T' is not implemented for 'struct S
int struct S::f2(struct S* this);
//_Impl _Trait T for struct S; // error: function 'f1' in '_Trait T' is not implemented for 'struct S'
int struct S::f2(struct S* this){
    return 1;
};
int struct S::f1(struct S* this){
    return 1;
};

_Impl _Trait T for struct S; // ok，struct S 已扩展声明了 _Trait 中所有成员函数
```

3. `<type>` 类型不允许是 _Trait

```c
_Impl _Trait T for struct S; // ok，支持通过 _Impl 对已有 struct/union/enum 或内置类型实现 _Trait
_Impl _Trait T for _Trait T; // error: function 'f1' in '_Trait T' is not implemented for '_Trait T'
```

4. 支持对 `typedef` 类型实现 _Trait

```c
typedef struct S S1;
_Impl _Trait T for S1;
```

##### 2.4.2.3. _Trait 类型的变量

我们可以定义 _Trait 指针类型的变量，并可以通过该指针变量进行函数调用等，具体使用方法如下：

```c
#include <stdio.h>

struct S {
    float num;
};

typedef _Trait Print {
    void print(This* this);
}P;
void struct S::print(struct S* this) {
    printf("This is a struct instance, valued %f\n", this->num);
}
void int::print(int* this) {
    printf("This is an int instance, valued %d\n", *this);
}

_Impl P for struct S;
_Impl P for int;

void test() {
    struct S s = { 0.0 };
    int a = 1;
    float b = 1.0;

    _Trait Print* p;
    p = &s; // ok，隐式转换
    p->print(); // expected result: This is a struct instance, valued 0.000000
    p = &a;
    p->print(); // expected result: This is an int instance, valued 1
    p = &b; // error: expected a pointer type which has implemented '_Trait Print', found 'float'
}
```

**规则：**

1. 支持对 _Trait 进行 `typedef`

```c
typedef _Trait Print {
    ...
}P;
```

2. 只允许声明 _Trait 指针类型的变量

```c
_Trait Print* p1; // ok
_Trait Print p2; // error: only _Trait pointer type is allowed to be declared
```

3. 如果 `<type>` 实现了 `<_Trait>`，那么指向这个 `<type>` 的指针可以被转换为 `<_Trait>` 类型的变量

```c
_Impl _Trait Print for struct S;

struct S s;
_Trait Print* t1 = &s; // 隐式转换
_Trait Print* t2 = (_Trait Print*)&s; // 显式转换
```

4. _Trait 指针类型的变量可以通过 `->` 方式调用该 _Trait 中的成员方法

```c
struct S s;
_Trait Print* t = &s;
t->print();
```

5. _Trait 指针类型的变量，允许用 `NULL` 赋值

```c
_Trait Print* p = NULL;
```

6. 允许指向 _Trait 的多级指针，但这种类型不能直接调用成员函数。不允许结构体的二级指针直接隐式转换成 _Trait 的二级指针

```c
_Trait Print* p;
p->print();
_Trait Print** q = &p; // ok
q->print(); // error: use of address-of-label extension outside of a function body
(*q)->print(); // ok
struct S s;
q = &&s; // error: tentative definition has type 'struct S' that is never completed
```

7. _Trait 指针类型的变量，不可以解引用

```c
_Trait Print *p;
int main(){
    *p; // error: use of undeclared identifier 'p'
}
```

8. _Trait 指针类型变量可以用 `const` / `volatile` 修饰

```c
const _Trait Print* p1;
volatile _Trait Print* p2;
```

9. 支持 _Trait 指针类型作为函数参数及返回值类型

```c
_Trait Print* get(_Trait Print* t) {
    return t;
}
```

10. 支持 _Trait 指针变量和 `NULL` 做比较（这里的比较仅包含 `==` 和`!=`，下同）

```c
_Trait Print* p = NULL;
if (p == NULL) {} // ok
if (p != NULL) {} // ok
```

11. 支持 _Trait 指针变量和非 _Trait 指针变量比较

```c
struct S {
    float num;
};
typedef _Trait Print {
    void print(This* this);
}P;
void struct S::print(struct S* this) {
    printf("This is a struct instance, valued %f\n", this->num);
}
// struct S 类型实现 _Trait F<int>，但 int 类型没有
_Impl _Trait Print for struct S;
int main(){
    int a = 1;
    int *p1 = &a;
    struct S s;
    struct S *p2 = &s;
    _Trait Print* p;
    if (p == p1) {}; // warning: expected a pointer type which has implemented '_Trait Print', found 'int *'
    if (p == p2) {}; // ok
    if (p == a) {};  // error: expected a pointer type which has implemented '_Trait Print', found 'int'
}

```

12. 支持 _Trait 指针变量和 _Trait 指针变量比较

```c
_Trait Print* t1 = NULL;
_Trait Print* t2 = NULL;
_Trait G *g = NULL;
if (t1 == g) {} // warning: 如果 _Trait 类型不同会报 warning
if (t1 == t2) {} // ok
```

##### 2.4.2.4. 类型转换

_Trait 类型转换只能在实现了对应 _Trait 的类型之间进行，将一个类型转换为另一个类型，同时保留原有类型的特性和方法。

**规则：**

1. _Trait 指针类型的变量，不允许强制转换为非指针类型

2. 支持 _Trait 指针类型强制转为非 _Trait 指针类型，但不支持隐式转换

```c
int a = 0;
_Trait T *p = &a; // 假设 int 类型实现了 _Trait T
int *q1 = p; // error: initializing 'int *' with an expression of incompatible type '_Trait T *'
int *q2 = (int*)p; // ok
struct S *q3 = (struct S*)p;
```

3.  _Trait 类型支持强制转换为 `void *`类型，但`void *` 指针无法转换为 _Trait 指针类型

```c
int a = 1;
_Trait T *p = &a; // 假设 int 类型实现了 _Trait T
void * q = (void *)p; // ok: _Trait 类型支持强制转换为 `void *`类型
_Trait T *p1 = (_Trait T *)q; // error: expected a pointer type which has implemented '_Trait T', found 'void'
_Trait T *p2 = q; // error: expected a pointer type which has implemented '_Trait T', found 'void'
```

#### 2.4.3. 泛型 _Trait 语法规则

泛型 _Trait 是指在 _Trait 中使用泛型类型参数，从而使 _Trait 的方法可以适用于不同类型，避免代码的重复编写。下面通过一些代码示例来了解泛型 _Trait 的使用方法。

##### 2.4.3.1. 泛型 _Trait 的定义

**语法：**

```c
_Trait TraitName<T1,T2,...,Tn> {
  // 定义泛型 _Trait 中的方法签名，可以使用泛型类型 T1,T2,...,Tn
};
```

与 _Trait 定义类似，`TraitName` 是泛型 _Trait 的名称，后面跟着一对尖括号，里面可以包含一个或多个泛型参数，在花括号里面可以定义一些方法的签名。同样，泛型 _Trait 中定义的方法不支持默认实现，必须由实现该泛型 _Trait 的类型提供具体实现。下面我们来看一个简单的例子：

```c
_Trait F<T1, T2> {
    T1 doSomeThing1(This* this);
    T1 doSomeThing2(This* this, T2 param);
};
```



**规则：**

1. 泛型 _Trait 定义只能出现在 top-level

```c
void test<T>() {
    _Trait F<T> {}; // error: _Trait is only allowed to be defined at top-level
}

struct MyStruct<T> {
    _Trait F<T> {}; // error: _Trait is only allowed to be defined at top-level
};
```

2. 泛型 _Trait 内要求函数首个入参且只有首个入参类型为 `This` 指针，命名为 `this`; `This` 指代实现了 _Trait 的具体类型

```c
_Trait F<T> {
    T doSomeThing1(This* this); // ok
    T doSomeThing2(This* a); // error: the first parameter of _Trait member function must be 'This* this'
    void doSomeThing3(T a, This* this); // error: the first parameter of _Trait member function must be 'This* this'
};
```

3. 泛型 _Trait 内只允许声明函数

```c
_Trait F<T> {
    void doSomeThing1(This* this) { // error: expected member name or ';' after declaration specifiers
        ...
    }
};
```

4. 泛型 _Trait 内可以没有方法签名

```c
_Trait F<T> {}; // ok
```

5. 不允许给泛型 _Trait 类型扩展成员函数

```c
void _Trait F<T>::getArea(_Trait F<T>* this) { // error: cannot combine with previous 'void' declaration specifier
	...
}

void _Trait F<int>::getArea(_Trait F<int>* this) { // error: cannot combine with previous 'void' declaration specifier
	...
}
```

##### 2.4.3.2. 实现泛型 _Trait

**语法：**

```c
_Impl <_Trait<SpecializationType>> for <type>;
```

我们可以通过 `_Impl` 关键字对已有 `struct`/`union`/`enum` 类型和内置类型实现 `_Trait<int>`/`_Trait<float>`等，需要注意的是，我们目前仅支持对实例化的 _Trait 类型进行 _Impl。直观的，我们来看一个简单的例子：

```c
_Trait F<T> {
    T f(This* this);
};

struct S {};
int struct S::f(struct S* this);
int int::f(int* this);

_Impl _Trait F<int> for int;
_Impl _Trait F<int> for struct S;
```

**规则：**

1. 在 _Impl 语句之前，一定存在泛型 `<_Trait>` 和 `<type>` 的定义
2. 仅支持 `_Impl` 实例化的 _Trait 类型

```c
_Impl _Trait F<T> for int; // error: use of undeclared identifier 'T'
```

3. 在 _Impl 语句之前，`<type>` 必须已经声明了 `<_Trait>` 中所有成员函数

```c
_Trait F<T> {
    T f1(This* this);
    T f2(This* this);
};

struct S{};

int struct S::f1(struct S* this){};
_Impl _Trait F<int> for struct S; // error: function 'f2' in '_Trait F<int>' is not implemented for 'struct S'
int struct S::f2(struct S* this){};
_Impl _Trait F<int> for struct S; // ok，struct S 已扩展声明了 _Trait 中所有成员函数
```

4. 支持通过 `_Impl` 关键字对已有 `struct`/`union`/`enum` 类型和内置类型实现 `_Trait<int>`/`_Trait<float>`，但`struct`/`union` 类型类型不能是泛型的

```c
struct S {};
struct G<T> {};
_Trait F<T> {};
_Impl _Trait F<int> for int; // ok
_Impl _Trait F<int> for struct S; // ok
_Impl _Trait F<int> for struct G<int>; // error: cannot _Impl _Trait for an instantiated type
```

5. `<type>` 类型不允许是 _Trait/泛型 _Trait

```c
_Impl _Trait F<int>  for _Trait S; // error: unexpected token for ImplTraitDecl
_Impl _Trait F<int>  for _Trait F<int>; // error: unexpected token for ImplTraitDecl
```

6. 支持对 `typedef` 类型实现泛型 _Trait

```c
typedef struct S S1;
_Impl _Trait F<int> for S1;
```

##### 2.4.3.3. 泛型 _Trait 类型的变量

我们可以定义泛型 _Trait 实例化后的指针类型变量，并可以通过该指针变量进行函数调用等，具体使用方法如下：

```c
#include <stdio.h>

struct S {};

_Trait F<T> {
    T foo(This* this);
};
int struct S::foo(struct S* this) {
    return 1;
}
int int::foo(int* this) {
    return 0;
}

_Impl _Trait F<int> for struct S;
_Impl _Trait F<int> for int;

void test() {
    struct S s;
    int a = 1;
    float b = 1.0;

    _Trait F<int>* p;
    p = &s; // ok，隐式转换
    p->foo(); // return 1
    p = &a;
    p->foo(); // return 0
    p = &b; // error: expected a pointer type which has implemented '_Trait F<int>', found 'float'
}
```

**规则：**

1. 只允许声明泛型 _Trait 实例化后的指针类型变量

```c
_Trait F<int>* p1; // ok
_Trait F<int> p2; // error: only _Trait pointer type is allowed to be declared
```

2. 如果 `<type>` 实现了 `<_Trait>`，那么指向这个 `<type>` 的指针可以被转换为 `<_Trait>` 类型的变量

```c
_Impl _Trait F<int> for struct S;

struct S s;
_Trait F<int>* t1 = &s; // 隐式转换
_Trait F<int>* t2 = (_Trait F<int>*)&s; // 显式转换
```

3. 泛型 _Trait 实例化后的指针类型变量可以通过 `->` 方式调用该泛型 _Trait 中的成员函数

```c
struct S s;
_Trait F<int>* t = &s;
t->foo();
```

4. 泛型 _Trait 实例化后的指针类型变量，允许用 `NULL` 赋值

```c
_Trait F<int>* p = NULL;
```

5. 泛型 _Trait 实例化后的指针类型变量，不可以解引用

```c
_Trait F<int> *p;
*p; // error: use of undeclared identifier 'p'
```

6. 允许指向泛型 _Trait 的多级指针，但这种类型不能直接调用成员函数。不允许结构体的二级指针直接隐式转换成泛型 _Trait 的二级指针

```c
_Trait F<int>* p;
p->foo();
_Trait F<int>** q = &p; // ok
q->foo(); // error: use of address-of-label extension outside of a function body
(*q)->foo(); // ok
struct S s;
q = &&s; // error: tentative definition has type 'struct S' that is never completed
```

7. 泛型 _Trait 实例化后的指针类型变量可以用 `const` / `volatile` 修饰

```c
const _Trait F<int>* p1;
volatile _Trait F<int>* p2;
```

8. 支持泛型 _Trait 实例化后的指针类型作为函数参数及返回值类型

```c
_Trait F<int>* get(_Trait F<int>* t) {
    return t;
}
```

9. 支持泛型 _Trait 实例化后的指针变量和 `NULL` 做比较（这里的比较仅包含 `==` 和`!=`，下同）

```c
_Trait F<int>* p = NULL;
p == NULL; // ok
p != NULL; // ok
```

10. 支持泛型 _Trait 实例化后的指针变量和非 _Trait 指针变量比较

```c
int a = 1;
int *p1 = &a;
struct S s;
struct S *p2 = &s;
_Trait F<int> *t = NULL;
// 假设struct S 类型实现 _Trait F<int>，但 int 类型没有
if (t == p1) {}; // warning
if (t == p2) {}; // ok
if (t == a) {}; // error: expected a pointer type which has implemented '_Trait F<int>', found 'int'
```

11. 支持指针变量和 _Trait 指针变量比较

```c
_Trait F<int> *t1 = NULL;
_Trait F<int> *t2 = NULL;
_Trait F<float> *t3 = NULL;
if (t1 == t2) {} // ok
if (t1 == t3) {} // warning: comparison of distinct pointer types ('_Trait F<int> *' and '_Trait F<float> *')
```

##### 2.4.3.4. 类型转换

泛型 _Trait 类型转换只能在实现了对应泛型 _Trait 的类型之间进行，将一个类型转换为另一个类型，同时保留原有类型的特性和方法。

**规则：**

1. 泛型 _Trait 实例化后的指针变量，不允许强制转换为非指针类型

```c
struct S s;
_Trait F<int> *p = &s; // 假设 struct S 类型实现了 _Trait F<int>
(struct S)p; // error: used type 'struct S' where arithmetic or pointer type is required
```

2. 支持泛型 _Trait 指针类型强制转为非 _Trait 指针类型，但不支持隐式转换

```c
struct S s;
_Trait F<int> *p = &s; // 假设 struct S 类型实现了 _Trait F<int>
struct S *q1 = p; // error: initializing 'struct S *' with an expression of incompatible type '_Trait F<int> *'
struct S *q2 = (struct S*)p; // ok
int *q3 = (int*)p; // ok
```

3. 泛型 _Trait 类型支持强制转换为 `void *`类型，但`void *` 指针无法转换为泛型 _Trait 指针类型

```c
struct S s;
_Trait F<int> *p = &s;
void * q = (void *)p; // ok: 泛型 _Trait 类型支持强制转换为 `void *`类型
_Trait F<int> *p1 = (_Trait F<int> *)q; // // error: expected a pointer type which has implemented '_Trait F<int>'', found 'void'
_Trait F<int> *p2 = q; // // error: expected a pointer type which has implemented '_Trait F<int>'', found 'void'
```

#### 2.4.4. 应用

```c
#include <stdio.h>

// 定义 _Trait
_Trait Shape {
    int getArea(This* this);
    int getSideLen(This* this);
};

struct Square {
    int side;
};

struct Rectangle {
    int width;
    int height;
};

int struct Square::getArea(struct Square* this) {
    int area = this->side * this->side;
    printf("the area of this square is %d.\n", area);
    return area;
}

int struct Square::getSideLen(struct Square* this) {
    int length = this->side * 4;
    printf("the side length of this square is %d.\n", length);
    return length;
}

int struct Rectangle::getArea(struct Rectangle* this) {
    int area = this->width * this->height;
    printf("the area of this rectangle is %d.\n", area);
    return area;
}

int struct Rectangle::getSideLen(struct Rectangle* this) {
    int length = (this->width + this->height) * 2;
    printf("the side length of this rectangle is %d.\n", length);
    return length;
}

// 为结构体类型实现 _Trait
_Impl _Trait Shape for struct Square;
_Impl _Trait Shape for struct Rectangle;

// _Trait 指针类型作为函数参数及返回值类型
_Trait Shape* get(_Trait Shape* s) {
    return s;
}

void test() {
    struct Square s = {.side = 5};
    struct Rectangle r = {.width = 2, .height = 3};
    _Trait Shape* shape = &s;
    // _Trait 指针变量调用方法
    shape->getArea(); // the area of this square is 25.
    // 强制转换
    ((_Trait Shape*)&s)->getSideLen(); // the side length of this square is 20.
    // 将指针赋值给 _Trait 指针类型的变量
    shape = &r;
    shape->getArea(); // the area of this rectangle is 6.
    // 隐式转换，将 struct Rectangle* 转为 _Trait Shape*
    _Trait Shape* shape2 = get(&r);
    shape2->getSideLen(); // the side length of this rectangle is 10
}
```

### 2.5. 运算符重载 ⚠️

> ⚠️ 警告
>
> 运算符重载目前是一个低优先级特性，可能存在错误和未定义的行为，请谨慎使用。

#### 2.5.1. 概述

通过给函数增加 operator 属性来定义一个函数，并告诉编译器，对于符合函数入参规则的该运算符需调用此函数来行使运算符功能。这个函数也叫做运算符的重载函数。

#### 2.5.2. 代码示例

```c
#include <assert.h>

struct square {
  int width;
  int height;
};

// 运算符‘+’号重载函数
__attribute__((operator+)) struct square squareAdd(struct square s1,
                                                   struct square s2) {
  struct square s = {s1.width + s2.width, s1.height + s2.height};
  return s;
}

int main() {
  struct square s1 = {100, 50};
  struct square s2 = {60, 110};
  // 在之前我们必须主动调用函数来完成结构体运算操作。
  struct square s3 = squareAdd(s1, s2);
  assert(s3.width == 160);
  assert(s3.height == 160);
  // 将函数加上重载标记后，现在我们可以直接对该结构体进行运算操作。
  struct square s4 = s1 + s2;
  assert(s4.width == 160);
  assert(s4.height == 160);
  return 0;
}
```

#### 2.5.3. 语法规则

1、在普通函数基础上，通过 `__attribute__((operator Op))` 属性标记该函数为运算符重载函数。

```c
__attribute__((operator OP)) function-declaration
```

代码示例：

```c
// 定义了一个“+”号运算符重载函数 
__attribute__((operator +))
struct square squareAdd(struct square s1, struct square s2){
    struct square s = {s1.width + s2.width, s1.height + s2.height};
    return s;
}
```
2、运算符重载函数只能是全局函数，不允许标记成员函数、`_Trait`声明的函数为重载函数。

3、支持重载的运算符列表。

| 类别           | 运算符                                                       |
| -------------- | ------------------------------------------------------------ |
| 双目算术运算符 | + (加)，- (减)，* (乘)，/ (除)，% (取模)                     |
| 关系运算符     | == (等于)，!= (不等于)，< (小于)，> (大于)，<= (小于等于)，>= (大于等于) |
| 位运算符       | \| (按位或)，& (按位与)，~ (按位取反)，^ (按位异或)，<< (左移)，>> (右移) |
| 单目运算符     | \+ (正)，- (负)，* (解引用)                                  |
| 成员访问运算符 | ->                                                           |
| 索引运算符     | []                                                           |

4、运算符重载函数入参和返回值要求。

| 运算符                        | 入参要求                                               | 返回值要求                                   |
| -------------------------- | -------------------------------------------------- | --------------------------------------- |
| 关系运算符                      | 只允许有两个入参, 且至少有一个参数是用户自定义类型，如结构体、枚举。                | 返回值类型必须是_Bool类型                         |
| *(解引用), <br />-> (成员访问运算符) | 只允许有一个入参，且第一个参数为用户自定义类型的指针类型，包括裸指针、可变借用指针、不可变借用指针。 | 返回值类型必须是指针类型，包括裸指针、可变借用指针、不可变借用指针、Rc指针。 |
| [] (索引运算符)                 | 只允许有两个入参，且第一个参数为用户自定义类型的指针类型，包括裸指针、可变借用指针、不可变借用指针。 | 返回值类型必须是指针类型，包括裸指针、可变借用指针、不可变借用指针、Rc指针。 |
| 其他                         | 单目运算符只允许有一个入参, 双目运算符值只允许有两个入参。函数至少有一个入参是用户自定义类型。   | 无                                       |

- 关系运算符重载代码示例

```c
#include <assert.h>

struct Foo {
  int x;
  int y;
};

// 参数至少有一个是用户自定义类型
__attribute__((operator>))
_Bool FooCompare(struct Foo A, struct Foo B) {
  return A.y > B.y;
};

int main() {
  struct Foo f1 = {180, 18};
  struct Foo f2 = {166, 22};
  assert(f2 > f1 && "compare error");
  return 0;
}
```

- 解引用运算符重载代码示例

```c
#include <assert.h>

struct MyPoint<T> {
  T *data;
};

// 入参和返回值必须是指针类型
__attribute__((operator*))
T * derefMyPoint<T>(struct MyPoint<T> *_Borrow p) {
  return p->data;
}

int main() {
  int data = 100;
  struct MyPoint<int> p = {
    &data
  };
  // 编译器匹配到重载函数后，自动对p取地址并传入重载函数，并对函数返回值做解引用。此处等效为(*derefMypoint(&_Mut p)) == 100
  assert(*p == 100);
  *p = 10;
  assert(*p == 10);
  return 0;
}
```

- 成员访问运算符重载代码示例

```c
#include <assert.h>

struct MyData<T> {
  T a;
};
struct MyPoint<T> {
  MyData<T> *data;
};

// 入参和返回值必须是指针类型
__attribute__((operator->))
MyData<T> * mDerefMyPoint<T>(struct MyPoint<T> *_Borrow p) {
  return p->data;
}

int main() {
  struct MyData<int> d = {
    100
  };
  struct MyPoint<int> p = {
    &d
  };
  // 编译器匹配到重载函数后，自动对p取地址并传入重载函数。此处等效为mDerefMyPoint(&_Mut p)->a == 100
  assert(p->a == 100);
  p->a = 10;
  assert(p->a == 10);
  return 0;
}
```

-  索引运算符重载代码示例

```c
#include <assert.h>
#define ARRLEN 10

struct MyArray<T> {
  T data[ARRLEN];
};

__attribute__((operator[]))
T *GetMyArrayData<T>(struct MyArray<T> *p, int index) {
  return &p->data[index];
}

int main() {
  struct MyArray<int> array;
  for (int i = 0; i < ARRLEN; i++) {
    // 编译器匹配到重载函数后，自动对p取地址并传入重载函数,并对函数返回值做解引用。此处等效为*GetMyArrayData(&_Mut p, i) = i
    array[i] = i;
  }
  assert(array[5] == 5);
  return 0;
}
```

-  运算符重载错误代码示例

```c
// error: 不允许定义无用户自定义入参类型的运算符重载函数。
__attribute__((operator+))
int squareAdd(int a, int b) { return a + b; }
```

5、运算符重载函数名不能与普通函数名冲突。对同一个运算符定义多个重载函数时，如果函数名不同并且参数类型不完全一致，允许同时存在。

```c
__attribute__((operator +))
struct square squareAdd(struct square s1, struct square s2) {
  /* code */
}
// 支持对同一个运算符多次重载
__attribute__((operator +))
struct oblong oblongAdd(struct oblong s1, struct oblong s2) {
  /* code */
}
```

7、运算符重载函数可以是泛型函数。

```c
#include <stdio.h>

struct Point<T> {
  T x;
  T y;
};

__attribute__((operator+))
struct Point<T> Add<T>(struct Point<T> lhs, struct Point<T> rhs) {
  T x1 = lhs.x + rhs.x;
  T y1 = lhs.y + rhs.y;
  struct Point<T> p = {
    .x = x1, .y = y1
  };
  return p;
}

__attribute__((operator*)) struct Point<T>
Mul<T>(struct Point<T> lhs, struct Point<T> rhs) {
  T x1 = lhs.x * rhs.x;
  T y1 = lhs.y * rhs.y;
  struct Point<T> p = {
    .x = x1, .y = y1
  };
  return p;
}

void test1() {
  struct Point<int> p1 = {
    .x = 1, .y = 2
  };
  struct Point<int> p2 = {
    .x = 3, .y = 4
  };
  // {.x = 4, .y = 6}
  struct Point<int> p3 = p1 + p2;
  printf("p3.x: %d, p3.y :%d\n", p3.x, p3.y);
}

void test2() {
  struct Point<int> p1 = {
    .x = 1, .y = 2
  };
  struct Point<int> p2 = {
    .x = 3, .y = 4
  };
  // {.x = 3, .y = 8}
  struct Point<int> p3 = p1 * p2;
  printf("p3.x: %d, p3.y :%d\n", p3.x, p3.y);
}

int main() {
  test1();
  test2();
  return 0;
}
```

## 3. 内存安全

毕昇 C 内存管理的目标是将常见的时间类内存安全问题，如悬挂引用/内存泄漏/重复释放堆内存/解引用空指针等常见的内存安全问题在编译阶段暴露出来。为此，毕昇 C 引入了以下机制与规则：
1. [所有权](#31-所有权)：引入 `_Owned` 关键字，确保对象分配、释放正确。
2. [借用](#32-借用)：引入 `_Borrow` 关键字，与所有权结合以避免指针悬垂等问题。
3. [Take](#33-take) 引入 `_Take` 关键字，支持在函数调用时通过指针转移所指对象中的所有权。
4. [数组与安全指针](#34-数组与安全指针)：引入 `_ArrayElem` 关键字配合 `_Owned` 与 `_Borrow`，明确区分指向单个对象的指针与指向数组元素的指针。
5. [非空指针](#35-非空指针)：引入 `_Nonnull` 与 `_Nullable` 关键字以明确指针是否允许为空、阻止潜在的空指针解引用。
6. [_Owned struct](#36-_owned-struct-类型)：代表带有析构函数、带所有权的结构体，使用户能用所有权管理非指针类型的资源。
7. [安全区](#37-安全区)：引入 `_Safe` 与 `_Unsafe` 关键字，在 `_Safe` 的安全区中使用更严格的语法检查以阻止不安全操作。
8. [初始化分析](#38-初始化分析)：通过更准确、更严格的初始化分析以更好地发现对未初始化内存的读取。

除此之外，[类型兼容](#39-类型兼容)章节介绍了毕昇C在引入类型限定符与 attribute 之后对类型兼容性定义的扩展。

毕昇C将由 `_Owned`、`_Borrow` 或 `_Take` 修饰的指针称为安全指针，将未使用这些限定符修饰的指针称为裸指针。C中所有时间类内存安全问题都是由裸指针的不慎使用导致的。比起裸指针，安全指针有更严格的类型检查和使用限制，可能导致悬垂引用、内层泄露等问题的代码均无法通过所有权和借用机制的检查，因此使用安全指针替代裸指针可以避免时间类内存安全问题。由于安全区中禁止解引用裸指针、只能解引用安全指针，且安全区有更严格的语法检查，因此毕昇C能够保证安全区内的代码不会导致时间类内存安全错误。其他机制在此基础上补充了额外的安全检查和保护覆盖。

毕昇C的语言特性目前无法提供对空间内存安全的保护，空间安全将会通过运行时检查机制来保证。

### 3.1. 所有权

#### 3.1.1. 前言

C 语言作为一种系统级编程语言，
提供了对指针的高度灵活的直接操作以及利用内存管理函数使开发者手动精细控制和管理内存的能力，
因而被广泛地应用于各种需要直接与硬件或内存等系统资源交互的领域和场景。
然而，这种内存管理模式存在容易导致内存泄漏、释放后使用、空指针解引用、缓冲区溢出和越界读写等内存安全问题。
内存安全问题不仅会造成资源的浪费，也可能导致程序行为错误，甚至导致程序崩溃，对程序的稳定性造成威胁。
内存安全问题可以划分为**时间内存安全**和**空间内存安全**两大类，其中时间内存安全包含内存泄漏、释放后使用、空指针解引用等，空间内存安全包括缓冲区溢出、越界读写等。
BiShengC 语言的内存管理为解决程序的时间内存安全问题，利用了**所有权特性**在编译期对潜在的内存安全问题进行检查，识别潜在的时间内存安全错误。

#### 3.1.2. 特性简介

BiShengC 语言的所有权特性被用于确保程序中的指针及其指向内存空间能被正确地管理。
在 BiShengC 语言中，使用`_Owned`关键字用来修饰一个指针类型，表明该指针拥有其指向的内存的所有权。
拥有所有权的指针必须确保其指向的内存在指针作用域结束前被显式释放，否则存在潜在的内存泄漏错误；
此外，一块堆内存只能同时被一个`_Owned`指针所拥有，`_Owned`指针为移动语义，这样避免了释放后使用等内存安全问题的发生。
以下是一段使用了所有权特性的 BiShengC 语言代码，用于了解所有权特性：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

int *_Owned foo(int *_Owned p) { return p; }

_Safe void bar(void) {
  // 通过提供的 safe_malloc 申请一块大小为 sizeof(int) 的堆内存，并将值设置为2
  int *_Owned p = safe_malloc(2);
  // 将 p 指向的堆内存转移给 q，后续不可再使用 p 访问这块内存，否则编译报错
  int *_Owned q = p;
  _Unsafe {
    // 通过函数参数转移走 q 的所有权，但通过函数返回值归还所有权
    q = foo(q);
    // 在 q 的作用域结束前调用 safe_free
    // 安全释放堆内存，此处不释放则会报内存泄漏错误
    safe_free((void *_Owned)q);
  }
  return;
}

int main() {
  bar();
  return 0;
}
```

在安全区，`_Owned`指针指向的内存一定为堆上内存（如通过`safe_malloc`函数申请出的堆内存），`_Owned`指针不可能指向栈内存，在作用域结束前必须转移所有权或释放（如`safe_free`函数进行释放）。

这两个函数的函数原型如下：
```c
T *_Owned safe_malloc<T>(T t);
void safe_free(void *_Owned);
```
可以通过`safe_malloc`申请足够存放`T`类型的堆空间，并初始化为`t`，当`_Owned`指针生命周期结束前，必须通过`safe_free`进行释放，在使用时，需要将`T *_Owned`指针转换为`void *_Owned`指针类型再释放，对于**多级指针，需要从内到外进行释放**；对于结构体内部有`_Owned`指针成员的情况，需要**先将结构体内全部`_Owned`指针成员释放后，才能释放结构体的`_Owned`指针**。

**`_Owned` 与泛型类型参数**

在泛型函数中，`_Owned` 修饰泛型类型参数（如 `T _Owned` 或 `_Owned T`）时，`_Owned` 应用于完整类型 `T`。当 `T` 实例化为 `int*` 时，`T _Owned` 和 `_Owned T` 都产生 `int* _Owned`（_Owned 指针），而非 `_Owned int*`。泛型定义时允许对类型参数使用 `_Owned`，有效性在实例化时检查。

函数使用示例：
```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *_Owned p;
  int *_Owned q;
};

_Safe void foo(void) {
  //变量所有权初始化
  int *_Owned pi = safe_malloc(1);
  // 结构体所有权初始化
  struct S s = {.p = safe_malloc(2), .q = safe_malloc(3)};
  struct S *_Owned s1 = safe_malloc(s);
  // 多级指针所有权初始化
  int *_Owned p = safe_malloc(1);
  int *_Owned *_Owned pp = safe_malloc(p);
  // 变量所有权释放
  safe_free((void *_Owned)pi);
  // 结构体所有权释放(从内到外)
  safe_free((void *_Owned)s1->p);
  safe_free((void *_Owned)s1->q);
  safe_free((void *_Owned)s1);
  // 多级指针所有权释放(从内到外)
  safe_free((void *_Owned) * pp);
  safe_free((void *_Owned)pp);
}

int main() {
  foo();
  return 0;
}
```

#### 3.1.3. 语法及语义规则

为实现所有权特性，BiShengC 语言引入了`_Owned`关键字用于修饰指针类型的变量。`_Owned`关键字与`const`、`restrict`以及`volatile`均属于类型修饰符。

具体而言，所有权特性的语法及部分语义规则有以下几点：

1. `_Owned`关键字仅允许在 BiShengC 语言编译单元内使用；

2. `_Owned`关键字仅被允许用于修饰指针类型，不允许修饰非指针类型，修饰多级指针时，每级指针的类型修饰可以不一样，规则与`const`类似；

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe int main(void) {
  int *_Owned p = safe_malloc(2);
  int _Owned a = 2; // error: _Owned 关键字必须修饰指针

  double *_Owned q = safe_malloc(1.1);
  double _Owned b = 1.1; // error: _Owned 关键字必须修饰指针

  int *_Owned *_Owned pp = safe_malloc(p); // ok: 可以修饰多级指针
  safe_free((void *_Owned)pp); // error: 多级指针释放时，应当从内向外释放
  safe_free((void *_Owned) * pp); 

  double *d = (double *)malloc(sizeof(double));
  double **_Owned pd = safe_malloc(d);
  free(*pd); // 也可直接 free(d);
  safe_free((void *_Owned)pd);
  safe_free((void *_Owned)q);
  return 0;
}
```

3. 允许使用`_Owned`关键字修饰结构体指针及结构体的指针成员；

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int m;
  int n;
};

struct R {
  int *_Owned p;
  double *_Owned q;
};

_Safe void test(void) {
  struct S s = {.m = 1, .n = 2};
  struct S *_Owned sp = safe_malloc(s);
  struct S _Owned so = {.m = 1, .n = 2}; // error: _Owned 不允许修饰结构体变量
  
  struct R r = {.p = safe_malloc(1), .q = safe_malloc(2.5)};
  struct R *_Owned rp = safe_malloc(r);
  safe_free((void *_Owned)sp);
  // 先释放结构体内的 _Owned 指针成员
  safe_free((void *_Owned)rp->p);
  safe_free((void *_Owned)rp->q);
  // 再释放结构体 _Owned 指针
  safe_free((void *_Owned)rp);
}

int main() {
  test();
  return 0;
}
```

4. `_Owned`不允许修饰`union`类型和`union`的成员，且`union`的每个成员均不能拥有`_Owned`修饰的成员；

```c
struct S {
  int a;
  int b;
};

struct T {
  int *_Owned p;
  struct S s;
};

union A {
  int a;
  int *_Owned p; // error: 禁止 union 成员用 _Owned 修饰
  struct S s;
  struct S *_Owned sp; // error: 禁止 union 成员用 _Owned 修饰
  struct T t; // error: 禁止 union 成员结构体有 _Owned 成员
  struct T *_Owned tp; // error: 禁止 union 成员用 _Owned 修饰
  struct T *trp; // ok: 不跟踪裸指针指向的变量的 _Owned 成员
};
```

5. 全局变量、静态变量不能是 `_Owned` 修饰的类型或是包含 `_Owned` 成员的结构体、数组。

```c
struct A { int *_Owned p; };

_Safe void test(void) {
  static int *_Owned ls_p; // error: 静态局部变量不能被 _Owned 修饰
  static struct A ls_a; // error: 静态局部变量不能是含 _Owned 成员的结构体
}
int *_Owned g_p; // error: 全局变量不能被 _Owned 修饰
struct A g_a; // error: 全局变量不能是含 _Owned 成员的结构体
int *_Owned g_arr[2]; // error: 全局数组元素不能被 _Owned 修饰
struct A g_arr2[2]; // error: 全局数组元素不能是含 _Owned 成员的结构体
```

6. `_Owned`指针不支持下标运算、算术运算（指针偏移操作），但支持比较运算。`_Owned _ArrayElem`指针支持下标运算（详见 [3.4.1.1 节](#3411-_owned-_arrayelem-指针)）。

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe int main(void) {
  int *_Owned p = safe_malloc(2);
  int *_Owned q = safe_malloc(3);
  
  p += 1; // error: _Owned 指针不支持算术运算符
  
  p[3] = 3; // error: _Owned 指针不支持下标运算符

  if (p == q) { // ok: _Owned 指针支持比较运算符
  }

  _Unsafe {
    safe_free((void *_Owned)p);
    safe_free((void *_Owned)q);
  }
  return 0;
}
```

7. `_Owned`修饰的类型与非`_Owned`修饰的类型之间不允许隐式类型转换；

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe int main(void) {
  _Unsafe {
    int *b = (int *)malloc(sizeof(int));
    int *_Owned p = b; // error: _Owned 指针不允许隐式类型转换
  }
  int *_Owned q = safe_malloc(3);
  int *c = q; // error: _Owned 指针不允许隐式类型转换
  safe_free((void *_Owned)q);
  return 0;
}
```

8. 禁止 `_Owned` 指针类型与裸指针类型之间的显式强制类型转换（包括非安全区）。当用户需要将裸指针转换为 `_Owned` 指针时，必须使用内置函数 `__take_from_raw` 显式表达所有权转移；当用户需要将 `_Owned` 指针转换为裸指针时：若需转移所有权，必须使用 `__move_to_raw` 显式表达所有权转移；若不需转移所有权，必须先取借用再进行转换，例如 `(T *)&_Mut *p`。以上转换均需在非安全区进行。对 `_Owned` 指针与裸指针之间转换的限制只对最外层指针类型生效；形如 `T*_Owned*` 与 `T**` 之间的转换视为裸指针之间的转换，在安全区不允许、非安全区允许显式执行。
指向类型不一致时，只允许`void * _Owned`类型与`T * _Owned`类型之间的显式强制转换。此类转换在[下文](#3143-强制类型转换) 有额外说明。其他指向类型不一致的 `_Owned` 指针之间不允许转换。

    **显式所有权转移接口**（内置函数）：
    - `__move_to_raw(p)`：将 `_Owned` 指针 `p` 转为裸指针并转移所有权，返回的裸指针与入参具有相同的 Nullability。
    - `__take_from_raw(p)`：将裸指针 `p` 转为 `_Owned` 指针并取得其所指对象的所有权，返回的 `_Owned` 指针与入参具有相同的 Nullability。

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放
int main() {
  int *pi1 = (int *)malloc(sizeof(int));
  int *_Owned pi2 = (int *_Owned)pi1;  // error: 不允许裸指针转换为 _Owned 指针
  int *_Owned pi3 = __take_from_raw(pi1);  // ok: 显式将裸指针所有权转移至 _Owned

  double *_Owned pd1 = safe_malloc(1.0);
  int *_Owned pi4 = (int *_Owned)pd1;   // error: pi4 和 pd1 基本类型不一致
  double *pd2 = __move_to_raw(pd1); // ok: 显式将 _Owned 所有权转移至裸指针

  double *_Owned pd3 = safe_malloc(1.5);
  void *_Owned pv1 = (void *_Owned)pd3; // ok: 允许显式转换为 void *_Owned

  void *_Owned * ppv1 = &pv1;
  void ** ppv2 = (void **) ppv1; // ok: 允许显式从 T *_Owned * 转为 T **
  ppv1 = (void *_Owned *) ppv2; // ok: 允许显式从 T ** 转为 T *_Owned *
  safe_free((void *_Owned)pi3);
  safe_free(pv1);
  free((void*)pd2);
  return 0;
}
```

```c
// 不转移所有权时，先取借用再转换为裸指针:
#include "bishengc_safety.hbs"
void foo(int *);
int main() {
  int *_Owned p = safe_malloc(1);
  int *raw_ptr = (int *)&_Mut *p; // ok: 先取借用再转为裸指针，不转移所有权
  foo(raw_ptr); // 使用 raw_ptr
  safe_free((void *_Owned)p);
  return 0;
}
```

```c
// _Owned 与裸指针转换函数保留入参指针的 Nullability
#include "bishengc_safety.hbs"
int main() {
  int * p1 = malloc(sizeof(int));
  if (p1 != nullptr) {
    int * _Owned p2 = __take_from_raw(p1); // p1 判非空后 __take_from_raw(p1) 可以赋值给非空的 p2
    safe_free((void*_Owned)p2);
  }
  p1 = malloc(sizeof(int));
  int * _Owned p3 = __take_from_raw(p1); // p1 未判空，空指针检查启用时此处报错
  safe_free((void*_Owned)p3);
}
```

9.  `_Owned`允许修饰指向`_Trait`的指针，假设有一个具体类型`S`，它实现了`_Trait T`，则：

    - `S * _Owned`类型可以隐式转换为`_Trait T * _Owned`类型；
    - `_Trait T * _Owned`类型允许被显式转换为`void * _Owned`类型。
    - 不允许`_Trait T* _Owned`与`_Trait T*`之间的类型转换。

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Trait T{};

_Impl _Trait T for int;

void test() {
  int *_Owned pi = safe_malloc(1);
  _Trait T *_Owned pti = pi; // ok: 隐式转换为 _Trait T *_Owned
  void *_Owned pvi = (void *_Owned)pti; // ok: 显式转换为 void *_Owned
  safe_free(pvi);
}

int main() {
  test();
  return 0;
}
```

10. 通过函数指针调用函数的时候，规则与一般的函数调用一样，会在函数调用时检查形参类型与实参类型是否匹配及返回类型与返回值类型是否匹配；

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

int deref_add(int *a, int *b) { return *a + *b; }
typedef int (*FTP)(int *, int *);
typedef int (*FTOP)(int *_Owned, int *);

void foo() {
  FTP ftp = deref_add;
  int *_Owned pa = safe_malloc(1);
  int *_Owned pb = safe_malloc(2);
  
  ftp(pa, pb); // error: 类型不匹配
  FTOP ftop = deref_add; // error: 类型不匹配
  safe_free((void *_Owned)pa);
  safe_free((void *_Owned)pb);
}

int main() {
  foo();
  return 0;
}
```

11.  _Owned 指针可以使用逻辑运算符。

```c
void logical_not(int *_Owned _Nullable p) {
  if (!p) { // equivalent: p == nullptr
  }
}
void logical_and(int *_Owned _Nullable p, int *_Owned _Nullable q) {
  if (p && q) { // equivalent: (p != nullptr) && (q != nullptr)
  }
}
void logical_or(int *_Owned _Nullable p, int *_Owned _Nullable q) {
  if (p || q) { // equivalent: (p != nullptr) || (q != nullptr)
  }
}
```

12. 允许 _Owned 指针作为 if while do-while for 语句和三元表达式的条件，不允许作为 switch 的条件。

```c
void foo(int *_Owned _Nullable p) {
  if (p) { // equivalent: p != nullptr
  }
  while (p) { // equivalent: p!= nullptr
  }
  do {
  } while (p); // equivalent: p != nullptr

  for (;p;) { // equivalent: p != nullptr
  }
  swtich (p) { // error
  default:
    break;
  }
  int x = p ? 2 : 1; // equivalent: p != nullptr ? 2 : 1
}
```

13. 允许在变量初始化、变量赋值和函数传参中将 _Owned 指针隐式转换为 _Bool，不会消耗其指向内容的所有权。

```c
void foo(int *_Owned _Nullable p) {
  _Bool flag = p; // equivalent: _Bool flag = p != nullptr;
}
void bar(int *_Owned _Nullable p, _Bool flag) {
  flag = p; // equivalent: flag = p != nullptr;
}
void use(_Bool);
void baz(int *_Owned _Nullable p) {
  use(p); // equivalent: use(p != nullptr);
}
```

14. 可以在逗号表达式中使用 _Owned 指针，逗号表达式是否消耗所有权取决于使用逗号表达式的场合

```c
int *_Owned _Nullable bar(int *_Owned _Nullable x) { return x; }

int *_Owned _Nullable foo(int *_Owned _Nullable p, int a) {
  if (++a, p) { // if 条件中不消耗所有权
    int *_Owned _Nullable q = (++a, p); // 初始化消耗 p 的所有权转移到 q
    int *_Owned _Nullable r = nullptr;
    r = bar((++a, q)); // 传参消耗 q 的所有权转移到形参 x，再由返回值通过赋值转移到 r
    return r;
  }
  return p;
}
```

#### 3.1.4. 所有权状态转移规则

在对所有权特性的语法和部分语义有了解后，本节将对所有权的状态转移规则进行详细阐述。
为更好地理解所有权特性对内存安全带来的保障，首先需要明白程序执行时的堆栈内存模型。

总体而言，程序执行时内存可分为栈区和堆区两个部分，这两部分内存一起为程序在运行时提供内存空间。
栈区即为调用栈，保存的是程序执行所需要维护的所有信息。
每当一次函数调用发生时，就会创建一个对应的栈帧，函数调用的上下文、函数的入参以及函数体内的局部变量就存在这个栈帧中。
栈帧的基址一般由 rbp 寄存器指向，而栈顶由 rsp 寄存器指向，两个寄存器共同标识了一个函数的栈帧。
当一次函数调用结束时，相应的栈帧就会在函数返回前被销毁，相应的内存空间也就得到释放。
这个过程是通过调整 rbp 寄存器的值为调用者的栈帧基址、rsp 的值为调用者的栈顶地址完成的，这也是为什么栈区的变量不需要显式释放。
对于堆区，则存放的是那些在运行时动态分配内存的数据。
一个典型的例子是对于`int *p = malloc(sizeof(int))`这种操作，需要由操作系统在堆区找到一块适合大小的内存空间用于分配，然后将这块内存的地址存在 p 中，指针 p 是程序的一个栈上变量。
虽然堆区的内存分配更为灵活，但却缺乏组织，不正确的内存管理很容易导致堆区的内存泄漏。
例如，当一次函数调用完成后，其局部变量 p 被销毁，而其指向的堆内存未被显式地调用`free(p)`进行回收，则这块堆内存将永远无法被回收，产生了内存安全错误。

利用 BiShengC 语言提供的所有权特性，可以用`_Owned`关键字对那些需要管理的指针进行标识，这样就可以在程序编译时检查出潜在的错误，避免在运行时出现错误。
以下是 BiShengC 语言所有权的核心规则：

1. 在 BiShengC 语言中每一个值都被一个`_Owned`指针变量所拥有，该`_Owned`指针变量即为值的所有者；
2. 一个值同时只能被一个`_Owned`指针变量所拥有，即一个值只能拥有一个所有者；
3. 当`_Owned`指针变量离开作用域范围时，需要释放其拥有的值所在的堆内存。

基于以上核心规则，接下来结合详细的代码示例进行具体介绍。

##### 3.1.4.1. 转移所有权

**1. 一个拥有所有权的变量`s1`被赋值给另一个变量`s2`是一个移动语义，该操作后变量`s1`失去了对值的所有权，原先的变量`s1`无法再使用。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe void foo(void) {
  int *_Owned p = safe_malloc(10);
  int *_Owned q = p;
  int *_Owned r = p; // error: p 的所有权已移交给q了
  _Unsafe {
    safe_free((void *_Owned)q);
    safe_free((void *_Owned)r);
  }
}

int main() {
  foo();
  return 0;
}
```

在这个例子中，`p`拥有一块堆内存的所有权，这块内存大小为`sizeof(int)`，存储的值为10。
在声明`q`时，将`p`的所有权转移给了`q`，`p`不再拥有对这块堆内存的所有权。
则在声明`m`时，便不可再将`p`的所有权转移给`m`，编译器会在此处报错。
因此，利用所有权特性，可以保证一个值只能拥有一个所有者。
（那么如果没有这条规则会出现什么后果呢？三个指针会同时指向一块内存，在作用域结束时对这块内存释放三次，出现重复释放的错误）

**2. 一个拥有所有权的变量`s1`作为整体被赋值给另一个变量`s2`时，如果`s1`内部还有其他拥有所有权的指针，则会全部都转移给`s2`。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *p;
  int *_Owned q;
};

void test(void) {
  struct S s = {.p = (int *)malloc(sizeof(int)), .q = safe_malloc(1)};
  struct S *_Owned s1 = safe_malloc(s);
  struct S *_Owned s2 = s1;
  int *_Owned p = s1->q; // error: q 的所有权被一并交给 s2 了
  safe_free((void *_Owned)s2->q);
  safe_free((void *_Owned)s2);
  safe_free((void *_Owned)p);
}

int main() {
  test();
  return 0;
}
```

在这个例子中，将`s1`指向堆内存的所有权转移给了`s2`，但同时`s1`内部还有一个拥有所有权的指针`s1->q`，因此也会一并将他的所有权转移给`s2->q`，后续再使用`s1->q`时便会报错。

**3. 一个拥有所有权的变量`s1`作为整体被赋值给另一个变量`s2`时，如果`s1`内部还有其他拥有所有权的指针，则必须保证内部其他`_Owned`指针均拥有所有权，才能将`s1`赋值给`s2`。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *_Owned p;
  int *_Owned q;
};

_Safe void foo(void) {
  struct S s = {.p = safe_malloc(2), .q = safe_malloc(3)};
  struct S *_Owned s1 = safe_malloc(s);
  int *_Owned p = s1->p;
  struct S *_Owned s2 = s1; // error: s1 已无对全部成员的所有权
  safe_free((void *_Owned)p);
  safe_free((void *_Owned)s2->p);
  safe_free((void *_Owned)s2->q);
  safe_free((void *_Owned)s2);
}

int main() {
  foo();
  return 0;
}
```

在这个例子中，我们先将`s1->p`的所有权转移走，然后试图整体转移`s1`的所有权给`s2`，但此时`s1->p`已经不再持有对任何一块堆内存的所有权，因此这个操作是不合法的。

**4. 一个拥有所有权的变量`s1`在失去其所有权后，可以通过赋值的方式使其再次拥有指向某块堆内存的所有权，这样就可以再次使用`s1`。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe void foo(void) {
  int *_Owned p = safe_malloc(10);
  // 移走 p
  int *_Owned q = p;
  // 重新拿到新元素的所有权
  p = safe_malloc(4);
  // 仍然可以将所有权交给其他指针
  int *_Owned m = p;
  safe_free((void *_Owned)q);
  safe_free((void *_Owned)m);
}

int main() {
  foo();
  return 0;
}
```

在这个例子中，`p`的所有权转移给`q`后，再次调用了`safe_malloc`函数为其重新赋予了一块堆内存的所有权，因此后续仍可将`p`的所有权转移给`m`。

**5. 不允许将所有权转移给一个已经拥有所有权的变量。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe void foo(void) {
  int *_Owned p = safe_malloc(12);
  int *_Owned q = safe_malloc(67);
  q = p; // error: p 有拥有其他指针的所有权
  safe_free((void *_Owned)p);
  safe_free((void *_Owned)q);
}

int main() {
  foo();
  return 0;
}
```

在这个例子中，试图将`p`的所有权转移给`q`，但`q`此时已经拥有所有权，再试图转移的话会使`q`原先指向的堆内存泄漏，因此无法进行转移，会在编译时报错。

**6. 如果一个变量`s1`拥有所有权，而其内部的`_Owned`指针变量的所有权已被转移，如果想再次赋予内部变量所有权，需要保证内部变量的所有父`_Owned`指针变量均拥有所有权。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *_Owned p;
  int *_Owned q;
};

_Safe void foo(void) {
  struct S s = {.p = safe_malloc(2), .q = safe_malloc(3)};
  struct S *_Owned s1 = safe_malloc(s);
  struct S *_Owned s2 = s1;
  s1->p = safe_malloc(5); // error: s1 已不再拥有所有权，无法给内部成员赋予所有权
  safe_free((void *_Owned)s2->p);
  safe_free((void *_Owned)s2->q);
  safe_free((void *_Owned)s2);
}

int main() {
  foo();
  return 0;
}
```

在这个例子中，`s1`、`s1->p`以及`s1->q`的所有权均被转移给了`s2`，后续再试图赋予`s1->p`所有权时，其父`_Owned`变量指针`s1`尚未拥有所有权，因此此次操作是非法的，会在编译时报错。

##### 3.1.4.2. 作用域结束时的内存释放

**1. 对于所有的`_Owned`指针变量，会在其词法作用域结束时检查其是否依然拥有堆内存的所有权，如果依然拥有，则存在内存泄漏错误。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *_Owned p;
  int *_Owned q;
};

_Safe void foo(void) {
  int *_Owned p = safe_malloc(2);
  struct S s = {.p = safe_malloc(2), .q = safe_malloc(3)};
  struct S *_Owned s1 = safe_malloc(s);
  struct S *_Owned s2 = s1;
  // safe_free((void *_Owned)p);
  // safe_free((void *_Owned)s2->p);
  // safe_free((void *_Owned)s2->q);
  // safe_free((void *_Owned)s2);
} // error: 未释放 s2 内部成员所有权及 s2 所有权；未释放 p 所有权

int main() {
  foo();
  return 0;
}
```

在这个例子中，当作用域结束时，编译器会发现`p`、`s2`、`s2->p`以及`s2->q`依然拥有其指向的堆内存的所有权，即这些堆内存都没有被释放，因此会编译失败并报告内存泄漏。

##### 3.1.4.3. 强制类型转换

**1. 允许将`T * _Owned`类型的变量通过强制类型转换转为`void * _Owned`类型，但转换成功的条件为变量依然拥有所有权且其内部的`_Owned`指针变量均已不拥有所有权。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *_Owned p;
  int *_Owned q;
};

_Safe void foo(void) {
  struct S s = {.p = safe_malloc(2), .q = safe_malloc(3)};
  struct S *_Owned s1 = safe_malloc(s);
  int *_Owned p = s1->p;
  _Unsafe {
    safe_free((void *_Owned)s1); // error: s1 仍然拥有内部成员(q)所有权，无法转为 void *_Owned
    safe_free((void *_Owned)p);
  }
}

int main() {
  foo();
  return 0;
}
```

在这个例子中，试图将`s1`强制类型转换为`void * _Owned`类型，但`s1->q`依然拥有所有权，因此转换失败。

注意，在涉及 `T * _Owned` 到 `void *` 的转换时，转换的顺序不同会导致语义不同:
1. 先将 `_Owned` 指针的指向类型转为 `void`，再使用 `__move_to_raw` 将 `_Owned` 指针转换为裸指针 (即`T * _Owned` 转 `void * _Owned` 转 `void *`): `T * _Owned` 指针必须具有所有权，但其指向的 `T` 内部所有 `_Owned` 指针变量必须**均不拥有所有权**才能进行转换。
2. 先使用 `__move_to_raw` 将 `_Owned` 指针转换为裸指针，再改变指向类型 (即`T * _Owned` 转 `T *` 转 `void *`): `T * _Owned` 指针必须具有所有权、其指向的 `T` 内部所有 `_Owned` 指针变量仍**拥有所有权**才能进行转换。

用户在需要将 `T * _Owned` 转成裸指针进行释放时，应先将其成员释放，再采用第一种转换顺序，将 `T * _Owned` 转为 `void * _Owned` 再转为裸指针进行释放。编译器会在 `T * _Owned` 转为 `void * _Owned` 时检查 `T` 内的 `_Owned` 指针均已转移所有权，避免内存泄露。除了需要释放对象的情况，其余场景均应采用第二种转换顺序，将 `T * _Owned` 内 `_Owned` 指针的所有权保留下来，以免后续使用已释放的指针。

以下是示例代码：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *_Owned p;
  int *_Owned q;
};

void myfree(struct S *_Owned ptr) {
  // 释放场景：采用第一种顺序 (T * _Owned 转 void * _Owned 转 void *)
  safe_free((void *_Owned) ptr->p);
  safe_free((void *_Owned) ptr->q);

  // free((void *)__move_to_raw(ptr)); // error: ptr内部已经没有所有权， 不能使用 __move_to_raw
  free(__move_to_raw((void *_Owned)ptr)); // ok
}
void *mymove(struct S *_Owned ptr) {
  // 其余场景：采用第二种顺序 (T * _Owned 转 T * 转 void *)
  // return __move_to_raw((void *_Owned)ptr); // error: ptr内部仍有所有权，不能转为 void *_Owned
  return (void *)__move_to_raw(ptr); // ok
}
```

**2. 允许将`void * _Owned`类型的变量通过强制类型转换转为`T * _Owned`类型，转换成功的条件为变量依然拥有所有权，转换成功后，得到的`T *_Owned`类型内部的`_Owned`指针变量均不拥有所有权。**
以下是一段代码示例及说明：

```c
struct S {
  int *_Owned p;
  int *_Owned q;
};

_Safe void *_Owned memAlloc(unsigned long);
_Safe void memFree(void *_Owned);

_Safe void foo(void) {
  struct S *_Owned sp = _Unsafe((struct S *_Owned)memAlloc(sizeof(struct S)));
  int *_Owned p = sp->p; // error: sp->p 此时未拥有所有权
  sp->q = _Unsafe((int *_Owned)memAlloc(sizeof(int)));
  *(sp->q) = 2;
  _Unsafe {
    memFree((void *_Owned)sp->q);
    memFree((void *_Owned)sp);
  }
}

int main() {
  foo();
  return 0;
}
```

在这个例子中，试图直接转移`sp->p`的所有权给`p`，但此时`sp->p`还未拥有所有权，因此编译报错。

##### 3.1.4.4. 函数调用与返回

**1. 函数调用和返回时，如果函数的形参或函数的返回值为`_Owned`指针类型，则要求传入的实参以及返回值必须拥有堆内存的所有权。**
以下是一段代码示例及说明：

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int *_Owned p;
  int *_Owned q;
};

struct S *_Owned foo(struct S s) {
  struct S *_Owned ret = safe_malloc(s);
  return ret;
}

void bar(void) {
  struct S s = {.p = safe_malloc(2), .q = safe_malloc(3)};
  int *_Owned p = s.p;
  struct S *_Owned s1 = foo(s); // error: s 已不再拥有全部内部成员的所有权
  safe_free((void *_Owned)p);
  safe_free((void *_Owned)s1->p);
  safe_free((void *_Owned)s1->q);
  safe_free((void *_Owned)s1);
}

int main() {
  bar();
  return 0;
}
```

在这个例子中，传入`F`函数的结构体变量`s`内部有两个`_Owned`指针变量，而`s.p`已经被转移走，因此这次函数调用是非法的，会编译报错。

##### 3.1.4.5. `_Owned` 指针可空性对所有权规则的影响

对于 `_Owned _Nullable` 指针 `p`，二元的“拥有所有权”和“失去所有权”状态会拓展为以下状态：
* `p` 必定为空。此时 `p` 一定没有所有权。
* `p` 必定非空。此时 `p` 具有“拥有所有权”和“失去所有权”状态，与 `p` 是 `_Nonnull` 时一致。
* `p` 可能为空。此时 `p` 具有“拥有所有权”和“失去所有权”状态，对应于 `p` 非空时的状态。

指针的可空状态判定见 [非空指针章节](#35-非空指针)。所有权规则会以以下准则进行拓展：
1. 当 `p` 不是必定为空时，其允许的操作与 `p` 必定非空时一致（除了不允许潜在的空指针解引用）。
2. 当 `p` 必定为空时，其允许的操作与使用空指针能够安全进行的操作一致。

对于 `_Owned _Nullable` 指针 `p`，下文叙述规则时:
1. “拥有所有权”包含了(1)`p` 必定非空、拥有所有权，或(2) `p` 可能为空、若非空则拥有所有权的情况。
2. “失去所有权”包含了(1)`p` 必定非空、失去所有权，(2) `p` 可能为空、若非空则失去所有权，或(3) `p` 必定为空的情况。

注：本节所述的规则由所有权分析和[非空指针分析](#35-非空指针)组合实现。非空指针分析关闭时，对 `_Nullable` 指针的解引用和 `_Nullable` 到 `_Nonnull` 指针的赋值限制不会生效。

###### `_Nonnull` 与 `_Nullable` 非空/可能为空的情况

对于 `_Owned _Nonnull` 指针 `p`，适用以下基准规则：

以下操作要求 `p` 拥有所有权，且执行后会失去所有权：
1. 使用 `p` 对其他 `_Owned` 或 `_Owned _Nullable` 指针进行初始化：`T * _Owned p2 = p`
2. 使用 `p` 对其他 `_Owned` 或 `_Owned _Nullable` 指针（要求必定没有所有权）进行赋值：`p2 = p`
3. 作为函数调用的实参传给 `_Owned` 或 `_Owned _Nullable` 形参：`foo(p)`
4. 作为 `_Owned` 或 `_Owned _Nullable` 返回值被返回：`return p`
5. 使用 `__move_to_raw` 或 `__move_array_to_raw` 显式转移所有权给裸指针：`__move_to_raw(p)` / `__move_array_to_raw(p)`

以下操作要求 `p` 拥有所有权，但执行后不会失去所有权：
1. 解引用：`*p = 42`，`p->v = 42`
2. 取借用：`&_Mut *p`、`&_Const *p`

以下操作要求 `p` 不拥有所有权，且执行后会获得所有权：
1. 对 `p` 进行赋值：`p = ...`

以下操作对 `p` 的所有权状态没有要求，也不会改变所有权状态：
1. 对指针的比较操作（如 `p == p2`，`p == nullptr` 等）

`p` 在退出作用域时如果仍拥有所有权，则会编译报错（报内存泄露）。

对于 `_Owned _Nullable` 指针 `p`，如果可空分析判定为必定非空，则其规则在上述基准上有以下变化：

1. 对 `p` 进行赋值：要求 `p` 不拥有所有权，执行后 `p` 的状态由右侧表达式决定：
   - 右侧必定为空：`p` 必定为空，右侧状态不变。
   - 右侧必定非空、拥有所有权：`p` 必定非空、拥有所有权，右侧变为必定非空、失去所有权。
   - 右侧可能为空、若非空则拥有所有权：`p` 可能为空、若非空则拥有所有权，右侧变为可能为空、必定失去所有权。

对于 `_Owned _Nullable` 指针 `p`，如果可空分析判定为"可能为空"，则规则在“必定非空”的基础上有以下变化：
1. **解引用不允许**：`*p = 42`、`p->v = 42` 等均不允许
2. **转移所有权操作的接收方仅限 `_Owned _Nullable` 类型**：上述"执行后会失去所有权"的 5 项操作，接收方只能为 `_Owned _Nullable` 类型（不能为 `_Nonnull`）。

###### `_Owned _Nullable` 必定为空的情况

对于 `_Owned _Nullable` 指针 `p`，如果可空分析判定为“必定为空”，则适用以下规则：

以下操作允许，且执行后状态不变：
1. 使用 `p` 对其他 `_Owned _Nullable` 指针进行初始化：`T * _Owned _Nullable p2 = p`
2. 使用 `p` 对其他 `_Owned _Nullable` 指针（要求必定没有所有权）进行赋值：`p2 = p`
3. 作为函数调用的实参传给 `_Owned _Nullable` 形参：`foo(p)`
4. 作为 `_Owned _Nullable` 返回值被返回：`return p`
5. 使用 `__move_to_raw` 或 `__move_array_to_raw`：`__move_to_raw(p)` 或 `__move_array_to_raw(p)`，返回空指针

解引用不允许：`*p = 42`，`p->v = 42`。

取借用允许：`&_Mut *p`、`&_Const *p`，结果必定为空。

允许对 `p` 进行赋值 `p = ...`，执行后根据等号右侧决定状态：
- 右侧必定为空：`p` 必定为空，右侧状态不变。
- 右侧必定非空、拥有所有权：`p` 必定非空、拥有所有权，右侧变为必定非空、失去所有权。
- 右侧可能为空、若非空则拥有所有权：`p` 可能为空、若非空则拥有所有权，右侧变为可能为空、必定失去所有权。

以下操作允许，不会改变 `p` 的状态：
1. 对指针的比较操作（如 `p == p2`，`p == nullptr` 等）

`p` 在退出作用域时不会编译报错（不会报内存泄露）。

##### 3.1.4.6. 数组中的 `_Owned` 元素

`_Owned` 修饰的类型以及包含 `_Owned` 类型的成员的结构体可以作为数组成员。由于编译器无法静态追踪数组内不同元素的所有权状态，因此毕昇C不区分数组内不同下标的 `_Owned` 指针的所有权状态，如果要改变所有权则必须使用循环对数组内所有元素都进行相同的变更。详细规则请见[3.4.3节](#343-_owned-类型作为数组成员)。

#### 3.1.5. `__forget`

`__forget(p)` 是一个内建函数，用于显式遗忘一个 `_Owned` 指针的所有权。它是一个纯分析器提示——编译器不做契约验证，也不生成任何代码，由用户保证断言成立。

`__forget` 只能在 `_Unsafe` 区域中使用，因为它绕过了编译器的非空指针检查。

```c
_Safe void foo(int *_Owned p) {
  __forget(p); // error: __forget is forbidden in the safe zone
}
```

语义规则：

1. `__forget` 的参数必须是一个可跟踪表达式：变量、结构体字段访问、数组元素、解引用，并可以链式组合，可外加括号/隐式转换。

```c
void foo(int c, int *_Owned p, int *_Owned q) {
  // 逗号、三元、显式类型转换都不是可跟踪表达式：
  _Unsafe { __forget((p, q)); }            // error
  _Unsafe { __forget(c ? p : q); }         // error
  _Unsafe { __forget((int *_Owned)p); }    // error
}
```

2. `__forget` 的参数类型必须是 `_Owned` 指针或（递归）包含 `_Owned` 指针字段的结构体。其他类型不能作为 `__forget` 的参数类型。

```c
struct Plain { int x; };
void foo(int *_Borrow p, int *q, int x, struct Plain t) {
  _Unsafe { __forget(p); } // error: __forget requires an _Owned pointer or a struct containing ownership
  _Unsafe { __forget(q); } // error: __forget requires an _Owned pointer or a struct containing ownership
  _Unsafe { __forget(x); } // error: __forget requires an _Owned pointer or a struct containing ownership
  _Unsafe { __forget(t); } // error: __forget requires an _Owned pointer or a struct containing ownership
}
```

3. 对于一个 `_Owned` 指针类型的可跟踪表达式 `e`，`__forget` 遗忘其所有权后，`e` 视为不再拥有所有权。

```c
T *_Owned safe_malloc<T>(T value);
void safe_free<T>(T *_Owned p);

struct S { int *_Owned p; };

void forget_local(void) {
  int *_Owned p = safe_malloc(42);
  _Unsafe { __forget(p); }
  struct S s = { safe_malloc(10) };
  _Unsafe { __forget(s.p); }
  // 所有权已被遗忘，不报泄漏
}
```

4. 对于一个结构体类型的可跟踪表达式 `e`，`__forget` 遗忘该结构体（递归，含嵌套字段）所有 `_Owned` 指针字段的所有权。

```c
struct Inner { int *_Owned p; };
struct Outer { struct Inner in; int *_Owned q; };

void forget_struct_var(void) {
  struct Outer t = { { safe_malloc(1) }, safe_malloc(2) };
  _Unsafe { __forget(t); } // t.in.p 与 t.q 的所有权一起被遗忘，不报泄漏
}
```

5. 对于包含数组访问的可跟踪表达式，只能在合格for循环中遗忘其所有权（见[3.4.3节](#343-_owned-类型作为数组成员)）。

```c
void forget_array_elem(void) {
  int *_Owned arr[2];
  for (int i = 0; i < 2; i++)
    arr[i] = safe_malloc(i);
  for (int i = 0; i < 2; i++)
    _Unsafe { __forget(arr[i]); }
  // 所有数组元素视为已被转移所有权，无需释放，不报泄漏
}

void forget_array_elem_outside_loop(void) {
  int *_Owned arr[2] = {safe_malloc(1), safe_malloc(2)};
  _Unsafe { __forget(arr[0]); } // error: cannot transfer ownership of array element `arr` outside a qualifying for-loop; use a full-range for-loop or safe_swap
}
```

6. 对于包含 `_Borrow` 指针解引用的可跟踪表达式，不能通过 `__forget` 遗忘其所有权。

```c
void forget_borrowed_owned(int *_Owned p) {
  int *_Owned *_Borrow q = &_Mut p;
  _Unsafe { __forget(*q); } // error: cannot take ownership of a borrowed value
}
```

#### 3.1.6. 源源变换

BiShengC 语言的 clang 编译器支持源源变换功能，即将`.cbs`文件转换为等价的`.c`文件。
所有权特性仅引入了`_Owned`关键字表示所有权，在源源变换时只会去掉所有的`_Owned`关键字，然后生成相应的`.c`代码。
关于源源变换的详细细节，请参考手册的源源变换章节。

### 3.2. 借用

借用作为毕昇C内存安全特性的重要组成部分，是对所有权的一个补充。前面小节描述了所有权特性(ownership)，对某个资源拥有所有权的主体，有责任释放这个资源。这个小节，将介绍对资源的借用(borrow)。

#### 3.2.1. 特性简介

如果我们只有 ownership 类型，由于函数调用、赋值等操作都会转移所有权，那么代码能力会非常受限。在编程时，我们常常需要表达“对某个资源进行借用”的概念，区别于“拥有某个资源”。正如现实生活中，如果一个人拥有某样东西，你可以从他那里借来，当使用完毕后，也必须要物归原主。

##### 3.2.1.1. 借用的作用

假设我们有这样的一个需求：创建一个文件，并且调用一些操作函数对文件进行读写操作。如果没有借用的概念，调用文件操作函数会导致文件指针所有权的转移，为了使文件指针在函数调用之后仍然可以被使用，我们需要再将所有权返回给调用方：
```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放
#include <stdio.h>

typedef struct {
  int file_id;
} MyFile;

MyFile *_Owned create_file(int id) {
  MyFile f = {.file_id = id};
  return safe_malloc(f);
}
void file_safe_free(MyFile *_Owned p) { safe_free((void *_Owned)p); }

MyFile *_Owned insert_str(MyFile *_Owned p, char *str) {
  // some operation to insert a string to file
  printf("%s to file %d\n", str, p->file_id);
  // 通过返回值，将所有权转移给调用方，避免所有权转移
  return p;
}

MyFile *_Owned other_operation(MyFile *_Owned p) {
  // some operation
  // 通过返回值，将所有权转移给调用方，避免所有权转移
  return p;
}

int main() {
  MyFile *_Owned p = create_file(0);
  char str[] = "insert str";
  // p的所有权先被移动到 insert_str 中，再通过返回值转移到调用方
  p = insert_str(p, str);
  p = other_operation(p);
  file_safe_free(p);
  return 0;
}
```
这种写法会造成文件指针所有权的频繁转移，在代码逻辑较为复杂的时候很容易出错，而且如果所有权被转移走了但是没有归还，后续将无法再使用该文件指针。有了借用，将对文件指针的借用作为参数传递给操作函数，函数返回之后文件指针仍可以用于后续其他操作，不再需要像上面那个例子一样，先通过函数参数传入所有权，然后再通过函数返回来传出所有权，代码更加简洁：
```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放
#include <stdio.h>

typedef struct {
  int file_id;
} MyFile;

MyFile *_Owned create_file(int id) {
  MyFile f = {.file_id = id};
  return safe_malloc(f);
}
void file_safe_free(MyFile *_Owned p) { safe_free((void *_Owned)p); }

void insert_str(MyFile *_Borrow p, char *str) {
  // some operation to insert a string to file
  printf("%s to file %d\n", str, p->file_id);
  // 无需返回所有权
}

void other_operation(MyFile *_Borrow p) {
  // some operation
  // 无需返回所有权
}

int main() {
  MyFile *_Owned p = create_file(0);
  char str[] = "insert str";
  // 所有权不会被移动
  insert_str(&_Mut * p, str);
  // 所有权不会被移动
  other_operation(&_Mut * p);
  file_safe_free(p);
  return 0;
}
```

示例中的`_Borrow`指针与`&_Mut`借用操作符将在下面的[3.2.1.2 借用的定义及借用操作符](#3212-借用的定义及借用操作符)中介绍。

##### 3.2.1.2. 借用的定义及借用操作符

毕昇 C 的**借用是一个指针类型，指向了借用对象存储的内存地址**。为表达借用的概念：
1. 引入新关键字`_Borrow`，用`_Borrow`来修饰指针类型 T*，表示 T 的借用类型。`_ArrayElem`也可以与`_Borrow`一并修饰指针类型 T*, 表示对 T 数组成员的借用类型。
2. 引入借用操作符 `& _Mut` 和 `& _Const`，其中，`& _Mut e`表示获取对表达式 e 的**可变借用**，`& _Const e`表示获取对表达式`e`的**只读借用**。此处要求表达式`e`是 lvalue（左值）与标准 C 中的取地址操作符`&`类似, 借用操作符实际上获取的是表达式`e`的地址，借用表达式`&_Mut e`和`&_Const e`的结果的值类别是 rvalue（右值）。

对于两个借用操作符，`&` 与 `_Mut`, `_Const` 之间可以有空格也可以没有。为了便于阅读，本手册中所有借用操作符都用没有空格的形式 `&_Mut` 和 `&_Const` 表示。

例如，我们可以创建指向局部变量`local`的可变借用`p1`和不可变借用`p2`，并使用它们：
```C
void use_immut(const int *_Borrow p) {}
void use_mut(int *_Borrow p) {}

void foo() {
  int local = 5;
  // p1是local的可变借用指针
  int *_Borrow p1 = &_Mut local;
  use_mut(p1);
  // p2是local的不可变借用指针
  const int *_Borrow p2 = &_Const local;
  use_immut(p2);
}

int main() {
  foo();
  return 0;
}
```
另外，表达式`e`如果是指针的解引用表达式(`*p`)，则`&_Mut *p`和`&_Const *p`分别可以看作对`p`指向的对象(也就是`*p`)取可变借用和不可变借用。`p`可以是裸指针（不能是函数指针）、`_Owned`指针和其它借用指针。**这样的取借用操作不对`*p`进行求值**, 例如`p`为空指针时不发生空指针解引用、`p`为`_Owned`指针时不发生所有权转移。带括号形式与 `_Safe/_Unsafe` 包裹形式与本形式等价：`&_Mut *(p)`、`&_Mut (*p)`、`&_Mut ((*(p)))`、`&_Mut _Unsafe(*p)` 等均与 `&_Mut *p` 等价，同样不对 `*p` 求值。获得的借用指针的 `_Nullable`/`_Nonnull` 属性与 `p` 相同，可空状态与 `p` 的可空状态相同。

```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

void foo() {
  int *x1 = malloc(sizeof(int));
  *x1 = 1;
  // p1借用了*x1
  int *_Borrow p1 = &_Mut * x1;
  int *_Owned x2 = safe_malloc(2);
  // p2借用了*x2
  int *_Borrow p2 = &_Mut * x2;
  int local = 3;
  int *_Borrow x3 = &_Mut local;
  // p3借用了*x3
  int *_Borrow p3 = &_Mut * x3;
  safe_free((void *_Owned)x2);
}

int main() {
  foo();
  return 0;
}
```

如果表达式 `e` 是数组下标表达式 `arr[i]`，则 `&_Mut arr[i]` 与 `&_Const arr[i]` 的结果类型为 `T *_Borrow _ArrayElem` 或 `const T *_Borrow _ArrayElem`，它们可以分别隐式转换为 `T *_Borrow` 或 `const T *_Borrow`。详细规则见 [3.4.1.2 节](#3412-_borrow-_arrayelem-指针)。

#### 3.2.2. 借用左值表达式和借用对象的生命周期

##### 3.2.2.1. 生命周期及其作用

我们可以对不同种类的对象取借用：`_Owned`指针、局部变量、全局变量、参数等，或是结构体的某个成员等。为了避免取借用得到的指针悬垂、导致程序使用本不该使用的数据，我们引入生命周期的概念来表示借用左值表达式和借用对象的有效作用域，并对两者的生命周期做检查。3.2.2的余下章节将详细介绍生命周期的具体规则。

以下 C 代码就是一个使用了悬垂指针的典型例子：

```C
int main() {
  int *p;
  {
    int local = 5;
    p = &local;
  }
  *p = 1;
  return 0;
}
```
这段 C 代码中`p`指向了内部block中的`local` 变量，但是`local`会在block结束的时候被释放，因此回到外部block后，`p`会指向一个无效的地址，是一个悬垂指针，它指向了提前被释放的变量`local`。可以预料到，`*p = 1` 会导致该段程序运行时出现未定义行为（undefined behavior）。当代码逻辑较为复杂时，这类异常行为很难被发现。

接下来我们使用毕昇 C 的借用特性改写上面的 C 代码：
```C
int main() {
  int local1 = 1;
  // 借用指针变量 p 必须使用前被初始化，否则会报错
  int *_Borrow p = &_Mut local1;
  {
    int local2 = 2;
    // 对 p 进行再赋值之后，p 不再借用 local1，而是借用 local2
    p = &_Mut local2;
  } // local2 的生命周期到这里结束
  *p = 3; // error: local2 的生命周期不够长
  return 0;
}
```

为了避免悬垂指针的问题，毕昇 C 规定：任何一个对资源的借用，都不能比资源的所有者的生命周期长。也就是说：借用左值表达式的生命周期，不能比借用对象的生命周期长。在这个例子中，对`*p`的解引用要求`p`的生命周期覆盖`*p = 3`这一行，而借用对象`local2`的生命周期在上一行作用域结束时就结束了。因此毕昇C通过检查借用左值表达式和借用对象的生命周期，在编译期就可以识别出这样的潜在安全风险。

##### 3.2.2.2. 借用左值表达式和借用对象

每个借用左值表达式（也就是 _Borrow 指针类型的左值表达式）都会有一个或多个借用对象，由以下规则决定：

1. 对于取借用操作(`&_Mut e`, `&_Const e`)得到的借用指针，除规则 2-5 所列的情形外，借用对象即为`e`。
2. 对于`&_Mut *p`, `&_Const *p`（`p`为`_Borrow`指针），借用对象即为`p`的借用对象。
3. 对于`&_Mut *p`, `&_Const *p`（`p`为`_Owned`指针或裸指针），借用对象为`p`所指向的对象。
4. 对于 `&_Mut arr[i]` / `&_Const arr[i]`（`arr` 为数组 lvalue），借用对象为 `arr[]`（整个数组）。
5. 对于 `&_Mut p[i]` / `&_Const p[i]`（`p`为`_Owned _ArrayElem`指针，`_Borrow _ArrayElem`指针，或者裸指针），借用对象为`p`所指向的对象所在的整个数组。
6. 如果在不同分支、循环语句中，借用指针有不同的借用对象，则在这些分支、循环语句结束后的执行路径交汇处，借用指针的借用对象是每条执行路径上最后的借用对象集合的并集。
7. 对于借用指针类型的函数形参，借用对象为调用点传递过来的借用对象。
8. 对于借用指针类型的函数返回值，该函数的形参中应有一个或多个借用类型的参数，返回值的借用对象是所有借用类型参数的借用对象的并集。
9. 如果借用左值表达式`e1`被另一个借用左值表达式`e2`借用（`e1`和`*e2`互为别名），对`*e2`赋值（如`*e2 = r`），则`*e2`的借用对象是原来`*e2`的借用对象和`r`的借用对象的并集合，并且也会更新`e1`的借用对象。

```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct S {
  int a;
};

int *_Borrow bar(int *_Borrow, int *_Borrow);

int g = 5;
void foo(int a, int *_Owned b, int *c, struct S d) {
  // 借用对象是普通局部变量
  int local = 5;
  int *_Borrow p1 = &_Mut local; // p1的借用对象是local
  int *_Borrow p2 = &_Mut * p1;  // p2的借用对象是local
  int *_Borrow p3 = p1;         // p3的借用对象是local

  // 借用对象是owned变量
  int *_Owned x1 = safe_malloc<int>(2);
  int *_Borrow p4 = &_Mut * x1; // p4的借用对象是*x1

  // 借用对象是裸指针变量
  int *x2 = malloc(sizeof(int));
  int *_Borrow p5 = &_Mut * x2; // p5的借用对象是*x2

  // 借用对象是结构体的某个字段
  struct S s = {.a = 5};
  int *_Borrow p6 = &_Mut s.a; // p6的借用对象是s.a

  // 借用对象是函数的返回值，与被调用函数的借用类型入参的 “借用对象” 一样
  int local1 = 10, local2 = 20;
  // 被调用函数bar有两个借用类型入参，因此p7的借用对象是local1和local2
  int *_Borrow p7 = bar(&_Mut local1, &_Mut local2);

  // 借用对象是全局变量
  const int *_Borrow p8 = &_Const g; // p8的借用对象是g

  // 借用对象是函数入参
  int *_Borrow p9 = &_Mut a;    // p9的借用对象是a
  int *_Borrow p10 = &_Mut * b; // p10的借用对象是*b
  int *_Borrow p11 = &_Mut * c; // p11的借用对象是*c
  int *_Borrow p12 = &_Mut d.a; // p12的借用对象是d.a

  // 借用对象是整个数组 arr[]
  int arr[8] = {0};
  int *_Borrow _ArrayElem p14 = &_Mut arr[2]; // p14 的借用对象是 arr[]

  // 分支、循环语句后执行路径交汇处，借用对象取并集
  {
    int local3 = 1;
    int local4 = 2;
    int *_Borrow p13;
    if (a > 0) {
      p13 = &_Mut local3; // p13的借用对象是local3
    } else {
      p13 = &_Mut local4; // p13的借用对象是local4
    }
    *p13 = 3; // p13的借用对象是local3和local4
  }

  safe_free((void *_Owned)b);
  safe_free((void *_Owned)x1);
}

void baz(void) {
  int a = 1, b = 2;
  int *_Borrow p = &_Mut a; // p的借用对象是a
  int *_Borrow *_Borrow q = &_Mut p; // q的借用对象是p
  *q = &_Mut b; // p和*q的借用对象是a和b
}

int main() {
  int a = 42;
  int *_Owned b = safe_malloc(73);
  int *c = &a;
  struct S d = {.a = 31};
  foo(a, b, c, d);
  return 0;
}
```

##### 3.2.2.3. 表达式的生命周期

一个变量的生命周期从它的声明开始，到当前整个语句块结束，这个设计被称为 Lexical Lifetime，因为变量的生命周期是严格和词法中的作用域范围绑定的。对于不是借用左值表达式的表达式（尤其是作为借用对象时），其生命周期是 Lexical Lifetime。我们给出具体的定义：

| 表达式种类 | | 生命周期定义 |
| ---- | ---- | ---- |
| 全局变量 | | 全局变量的生命周期是整个程序，从程序开始到退出，一直存在 |
| 局部变量 | owned变量 | 从变量定义开始，到它被 move 走结束（_Owned struct类型如果没有被move，生命周期会在当前block结束的时候结束）
| | 非owned非borrow变量 | 从变量定义开始，到当前 block 结束 |
| 局部字面量 | "string literal" | 整个程序，从程序开始到退出，一直存在 |
| | (struct S) { ... } | 从使用处开始，到当前 block 结束的时候结束
| e->field | | *e 的生命周期 |
| e.field | | e 的生命周期 |
| e[index] 或 *e (e是数组) | | e 的生命周期 |
| e[index] 或 *e (e是指针) | e是`_Owned`指针 | e的生命周期。`_Owned`指针`e`所指的对象`*e`的生命周期与`e`相同 |
|  | e是`_Borrow`指针 | e 的借用对象的生命周期 |
|  | e是裸指针 | 全局生命周期[1] |

[1] 毕昇C不会分析裸指针的实际指向对象、不会根据其实际指向对象来约束生命周期。例如：

```C
void f1() {
  int a = 1;
  int *p = &a;
  int *_Borrow p1 = (int *_Borrow)(int *)(&_Mut *p); // 不分析p1的借用对象(*p)
  int *_Borrow p2 = &_Mut *&a; // 不分析p2的借用对象(a)
}
```

对于借用左值表达式，Lexical Lifetime 过于保守了，某些情况下借用左值表达式的作用范围被过度拉长了，以至于某些实质上是安全的代码也被阻止了，这在一定程度上限制了程序员能编写出的代码。因此，毕昇 C 为借用左值表达式引入 Non-Lexical Lifetime（简写为NLL），用更精细的手段计算借用左值表达式真正起作用的范围。

借用左值表达式`e`的 NLL 范围取以下两者更长的那个：
1. 从借用处开始，一直持续到最后一次使用的地方；
2. 从借用处开始，且如果借用左值表达式`e`呗另一个借用左值表达式`e1`借用（如`e1 = &_Mut e`或`e1 = &_Const e`），则`e`的 NLL 持续到`e1`的 NLL 结束处。

如果借用左值表达式是一个标识符（如`p`），则`p`在被赋值后会开始一个新的生命周期并结束旧的生命周期。

其中，以下场景属于对借用左值表达式 `p` 的使用：
1. 函数调用，如 `use(p)`
2. 函数返回 `return p`
3. 解引用 `*p`
4. 成员访问 `p->field`
5. 赋值 `q = p`、取借用`&_Mut p`/`&_Const p`/`&_Mut *p`/`&_Const *p`、类型转换
6. 若 `p` 的类型为 `T *_Borrow _ArrayElem`：下标 `p[i]`、指针算术 `p + n` / `p += n` / `p - n` / `p -= n`、自增自减 `++p` / `p++` / `--p` / `p--`、指针相减 `p - q`（`q` 为同类型的 `_Borrow _ArrayElem`）

举例来说：
```C
void use(int *_Borrow p) {}
void other_op() {}

// 本例中p的NLL是分段的，每段NLL都有一个借用对象
void foo() {
  int local1 = 1, local2 = 2;  //#1
  int *_Borrow p = &_Mut local1; //#2，p的第一段NLL开始，借用对象为local1
  other_op();                  //#3
  use(p);                      //#4，p的第一段NLL结束
  other_op();                  //#5
  p = &_Mut local2;             //#6，p的第二段NLL开始，借用对象为local2，由于后面没有再对p的使用，p的NLL结束
  other_op();     //#7
}
// p的NLL是：[2,4]->local1, [6,6]->local2

int main() {
  foo();
  return 0;
}
```

##### 3.2.2.4. 借用的生命周期约束

对于借用，我们有这样的生命周期约束：**借用左值表达式的生命周期，不能比借用对象的生命周期长**。如果一个借用有多个借用对象，取生命周期最短的那个进行比较。

举例来说：
```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

void use(int *_Borrow p) {}
int *_Borrow call(int *_Borrow p, int *_Borrow q) { return p; }

// 本例中，p的生命周期为[2,4]，借用对象local的生命周期为[1,4]，满足生命周期约束
void test1() {
  int local = 5;              //#1
  int *_Borrow p = &_Mut local; //#2
  use(p);                     //#3
} //#4

// 本例中，p 的生命周期有两段：
// ok: 第一段为 [2,2]，借用对象 local1 的生命周期为 [1,8]，满足生命周期约束
// error: 第二段为 [5,7]，借用对象 local2 的生命周期为 [4,6]，不满足生命周期约束
void test2() {
  int local1 = 5;              //#1
  int *_Borrow p = &_Mut local1; //#2
  {                            //#3
    int local2 = 5;            //#4
    p = &_Mut local2;           //#5
  }                            //#6
  use(p);                      //#7
} //#8

// 本例中p的生命周期有两段：
// ok: 第一段为[2,2]，借用对象local1的生命周期为[1, 8]，满足生命周期约束
// error: 第二段为[5,7]，借用对象有两个，分别是local1和local2，其中local2的生命周期为[4, 6]，不满足生命周期约束
void test3() {
  int local1 = 5;                       //#1
  int *_Borrow p = &_Mut local1;          //#2
  {                                     //#3
    int local2 = 5;                     //#4
    p = call(&_Mut local1, &_Mut local2); //#5
  }                                     //#6
  use(p);                               //#7
} //#8

// 本例中，if分支对p进行了重新赋值，在#10
// error: use(p)时，p的借用对象local2的生命周期已经结束，不满足生命周期约束
// ok: else 分支满足生命周期约束
void test4() {
  int local = 5;              //#1
  int *_Borrow p = &_Mut local; //#2
  int local1 = 5;             //#3
  if (rand()) {               //#4
    int local2 = 5;           //#5
    p = &_Mut local2;          //#6
  } else {                    //#7
    p = &_Mut local1;          //#8
  }                           //#9
  use(p);                     //#10
}

//本例中，p的生命周期为[2,4]，借用对象*x的生命周期为[1,3]，不满足生命周期约束，error
void test5() {
  int *_Owned x = safe_malloc<int>(5); //#1
  int *_Borrow p = &_Mut * x;           //#2
  safe_free((void *_Owned)x);          //#3
  use(p);                             //#4
} //#5

int main() {
  test1();
  test2();
  test3();
  test4();
  test5();
  return 0;
}
```

当从一个借用指针创建出一个新的借用指针，我们称该操作为 reborrow （再借用），该操作也是借用的一种，同样需要满足上述生命周期要求。

#### 3.2.3. 可变借用和不可变借用

毕昇 C 将借用指针的权限进行了分级，分为可变（mut）借用和不可变（immut）借用，我们可以通过操纵可变借用指针来读写借用对象的内容，通过不可变借用指针，我们只能读取借用对象的内容，但是不能修改它。例如：
```C
// 可变借用指针类型为 T *_Borrow
void use_mut(int *_Borrow p) {
  // 通过可变借用指针，可以修改借用对象的值
  *p = 5;
  // 通过可变借用指针，可以读取借用对象的值
  int a = *p;
}

// 不可变借用指针类型为 const T *_Borrow
void use_immut(const int *_Borrow p) {
  *p = 5; // error: 无法通过不可变借用指针，来修改借用对象的值
  // 通过不可变借用指针，可以读取借用对象的值
  int a = *p;
}

int main() {
  int i = 1;
  int *_Borrow pmi = &_Mut i;
  use_mut(pmi);
  const int *_Borrow pimi = &_Const i;
  use_immut(pimi);
  return 0;
}
```

##### 3.2.3.1. `&_Mut e`要求 e 是可修改的

`&_Mut e`和`&_Const e`要求表达式 e 是 lvalue，即 e 是可以被取地址的，对于可变借用表达式`&_Mut e`，我们还要求 e 是可变的，具体规则按照下列情况递归：
| lvalue表达式 | 是否可修改 |
| ---- | ---- |
| ident | 变量 ident 没有被 const 修饰，且ident 不能是函数名 |
| "string literal" | 不允许，因为字符串常量保存在常量区，不能写。尝试对字符串字面量进行可变借用（如`&_Mut "hello"`或`&_Mut * "hello"`）会导致编译错误 |
| (struct S) { ... } | 允许 |
| e->field | 要求 e 是可变借用指针，或者是指向可修改类型（无 const 修饰）的 _Owned 指针，或者是指向可修改类型的裸指针，且field没有被const修饰，多级 field 的情况应该要求每一级的 field 都没有 const 修饰 |
| e.field | 要求 e 是可变的，且field没有被const修饰，多级 field 的情况应该要求每一级的 field 都没有 const 修饰 |
| e[index] 或 *e (e是数组) | 要求 e 是可变的 |
| e[index] 或 *e (e是指针) | 要求 e 是可变借用指针，或者是指向可修改类型的 _Owned 指针，或者是指向可修改类型的裸指针 |

##### 3.2.3.2. 可变借用同时只能存在一个

如果有两个或更多的指针同时访问同一数据，并且至少有一个指针被用来写入数据，可能会导致未定义行为。由于借用本质上也是指针，所以为了避免上述问题，毕昇 C 规定，**同一时刻，对于同一个对象，要么只能拥有一个可变借用, 要么任意多个不可变借用**。
```C
void write(int *_Borrow p) {}
void read(const int *_Borrow p) {}

void test1() {
  int local = 1;
  int *_Borrow p1 = &_Mut local;
  int *_Borrow p2 = &_Mut local; // error: 同一时刻最多只能有一个指向local的可变借用左值表达式
  write(p1);
  write(p2);
}

void test2() {
  int local = 1;
  int *_Borrow p1 = &_Mut local;
  const int *_Borrow p2 = &_Const local; // error: 指向local的可变和不可变借用不能同时存在
  write(p1);
  read(p2);
}

void test3() {
  int local = 1;
  const int *_Borrow p1 = &_Const local;
  int *_Borrow p2 = &_Mut local; // error: 指向local的可变和不可变借用不能同时存在
  read(p1);
  write(p2);
}

int main() {
  test1();
  test2();
  test3();
  return 0;
}
```

如果同时存在对一个变量的可变借用和不可变借用，可能会出现通过可变借用修改借用对象的内存状态，然后再使用不可变借用访问被修改的内存，从而导致未定义行为的情况。
例如：

```C
#include <stdio.h>

struct A {
  int *p;
};

const int *_Borrow struct A::get_p(This *_Borrow this) {
  return &_Const * (this->p);
}

void struct A::free_p(This *_Borrow this) { free(this->p); }

int main() {
  struct A a = {.p = malloc(sizeof(int))};
  // q借用了a.p
  const int *_Borrow q = a.get_p();
  // a.p指向的内存被释放
  a.free_p(); // error: a 被可变借出了多次
  // *q的操作可能会导致未定义行为
  printf("%d\n", *q);
  return 0;
}
```

上述代码中，`a.free_p()`实际上使用了一个指向 a 的可变借用，该可变借用会使在它之前被定义的借用 q 失效，由于`printf("%d\n", *q)`使用了失效的 q，毕昇 C 编译器会报错，也就阻止了不安全行为的发生。

对数组取可变借用时（如 `&_Mut arr[i]`）， 借用的互斥范围包括整个数组 `arr[]`：在某一可变借用的 NLL 有效期内，不能同时对 `arr` 再取第二个可变借用，也不能通过冻结的数组名或借用读写 `arr` 的其它元素。

由于不可变借用不会导致借用对象被修改，因此同一时刻可以拥有任意多个不可变借用，例如：
```C
void read(const int *_Borrow p) {}

void test() {
  int local = 5;
  const int *_Borrow p1 = &_Const local;
  const int *_Borrow p2 = &_Const local;
  read(p1);
  read(p2);
}

int main() {
  test();
  return 0;
}
```

#### 3.2.4. 借用对借用对象的影响

##### 3.2.4.1. 不可变借用对借用对象的影响

对表达式 e 做不可变借用， 即`&_Const e`，表达式 e 进入 "只读" 状态。在这个不可变借用的生命周期结束之前，e 只能读不能修改，也不能被取可变借用。如果 e 是 _Borrow 指针类型，则 *e 也进入只读状态。如果 e 是结构体类型，则 e 的所有成员都进入只读状态。如果 e 是数组类型，则数组的所有元素都进入只读状态。

| 不可变借用表达式 | 借用对象的状态 |
| ---- | ---- |
| &_Const ident | 变量 ident 进入 “只读” 状态 |
| &_Const "string literal" | 临时变量永远是 “只读” 状态 |
| &_Const (struct S) { ... } | 临时变量进入 “只读” 状态 |
| &_Const e->field | e->field 进入 “只读” 状态，也不允许整体修改 *e。但允许修改 e 指向的其它成员，或者对其它成员做可变借用 |
| &_Const e.field | e.field 进入 “只读” 状态，也不允许整体修改 e。但允许修改 e 的其它成员，或者对其它成员做可变借用 |
| &_Const e[index] 或 &_Const *e (e是数组) | e 进入 “只读” 状态 |
| &_Const e[index] 或 &_Const *e (e是指针) | e 指向的对象进入 “只读” 状态。如果 e 是 _Owned 指针类型，则 e 也进入只读状态。如果 e 是 _Borrow 指针类型（即 reborrow 的情况）或裸指针，则允许修改 e 的指向，且修改指向后 e 的可读写属性恢复到 reborrow 之前。 |

##### 3.2.4.2. 可变借用对借用对象的影响

对表达式 e 做可变借用， 即`&_Mut e`，表达式 e 进入 "冻结" 状态。在这个可变借用的生命周期结束之前，e 不能读，不能修改（包含被move），也不能被借用。如果 e 是 _Borrow 指针类型，则 *e 也进入冻结状态。如果 e 是结构体类型，则 e 的所有成员都进入冻结状态。如果 e 是数组类型，则数组的所有元素都被冻结。

| 可变借用表达式 | 借用对象的状态 |
| ---- | ---- |
| &_Mut ident | 变量 ident 被冻结 |
| &_Mut "string literal" | 编译错误（字符串字面量是不可变的，不能进行可变借用） |
| &_Mut (struct S) { ... } | 临时变量被冻结 |
| &_Mut e->field | e->field 被冻结，不允许读写 e->field，不允许整体修改 *e，但允许修改 e 指向的其它成员，或者对其它成员做可变借用 |
| &_Mut e.field | e.field 被冻结，不允许读写 e.field，不允许整体修改 e，但允许修改 e 的其它成员，或者对其它成员做可变借用 |
| &_Mut e[index] 或 &_Mut *e (e是数组) | e 被冻结 |
| &_Mut e[index] 或 &_Mut *e (e是指针) | e 指向的对象被冻结。如果 e 是 _Owned 指针类型，则也不允许读写 e；如果 e 是 _Borrow 指针类型（即 reborrow 的情况）或裸指针，则允许修改 e 的指向，且修改指向后可以对 *e 及其直接或间接成员进行读写、取借用。 |

#### 3.2.5. 函数原型中包含借用类型

1. 如果函数返回类型是借用类型，那么函数必须有借用类型的形参。`_Take` 形参所指对象中的借用不计入这条要求，详见 3.3.3 节。

2. 如果函数参数中有一个借用类型的参数，函数返回是借用类型，那么我们直接认为这个返回值的借用，是来自于这个借用类型参数，返回的借用的 “借用对象” 与这个借用类型参数的 “借用对象” 一样，这个返回的借用也应该满足前面提到的那些借用规则。

3. 如果函数参数中有多个借用类型的参数，函数返回是借用类型，那么我们直接认为这个返回值的借用，其“借用对象”是所有借用类型参数的 “借用对象”的并集，这个返回的借用也应该满足前面提到的那些借用规则。

4. 在函数定义内，对于借用指针类型的形参，其借用对象为调用点传递过来的“借用对象”，这些对象的生命周期覆盖整个函数。

5. 在函数定义内，对于函数形参中的借用类型形参 pa1、pa2，如果 pa1、pa2 任意一个是多级借用类型，则禁止`pa1`、`*pa1`（包括与他们别名的局部变量）等与`pa2`、`*pa2`（包括与他们别名的局部变量）等之间赋值。

6. 函数的返回值类型禁止多级借用类型。

```C
int *_Borrow f1(int *_Borrow p) { return p; }
int *_Borrow f2(int *_Borrow p1, int *_Borrow p2) { return p1; }
int *_Borrow *_Borrow f3(int *_Borrow *_Borrow p); // error

void f4(int *_Borrow *_Borrow p, int *_Borrow *_Borrow q) {
  p = q; // error
  *p = *q; // error
}

void test() {
  int local = 5;
  int *_Borrow p1 = f1(&_Mut local);
  /* 函数 f1 的参数创建了一个对 local 的可变借用，这个借用被传递给了返回值 p1，
     导致 p1 相当于是对 local 的一个可变借用, 所以返回值 p1 的借用对象是
     local, 在 p1 的生命周期结束之前，local 会一直被冻结。*/

  int local1, local2;
  int *_Borrow p2 = f2(&_Mut local1, &_Mut local2);
  /* 函数 f2 的参数创建了一个对 local1 和 local2
     的可变借用，这两个借用被传递给了返回值 p2， 导致 p2 相当于是对 local1 和
     local2 的一个可变借用, 所以返回值 p2 的借用对象是 local1 和 local2, 在 p2
     的生命周期结束之前，local1 和 local2 一直被冻结。*/
}

int main() {
  test();
  return 0;
}
```

#### 3.2.6. struct定义中包含借用类型

如果结构体包含借用类型的成员，那么毕昇C会为该结构体整体计算 NLL。访问结构体的成员时，如果该成员是借用类型，那么它的生命周期是整个结构体的生命周期。该结构体的借用对象是所有借用类型成员的借用对象的并集，该结构体的生命周期不能比任意一个借用对象的生命周期长。

```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

struct R {
  int *_Borrow m1;
  int *_Borrow m2;
};

void test() {
  int local1, local2;
  struct R r = {.m1 = &_Mut local1, .m2 = &_Mut local2};
  // 在 r 的生命周期结束之前，local1 和 local2 一直被冻结。
  // 因为变量 r 在初始化的时候创建了一个对 local1 和 local2 的可变借用，
  // 导致 r 同时包含对 local1 的一个可变借用，也包含对 local2 的可变借用。
}

int main() {
  test();
  return 0;
}
```

#### 3.2.7. 借用左值表达式的解引用操作

允许对借用指针变量解引用，与标准 C 的解引用操作一致：对借用指针变量`p`解引用的语法为 `*p`。

对于 `T * _Borrow` 或 `const T * _Borrow` 类型的借用左值表达式 `e`，其解引用 `*e` 的类型为 `T`。

如果`p`是指向`T`类型的借用，`o`是`T`类型的 lvalue，对于`*p`表达式，有如下限制：
| | T是Copy语义 | T是Move语义 |
| ---- | ---- | ---- |
| p是immut借用 | *p = expr; 不允许 | *p = expr; 不允许 |
| | o = *p; 允许 | o = *p; 不允许|
| p是mut借用 | *p = expr; 允许 | *p = expr; 不允许 |
| | o = *p; 允许 | o = *p; 不允许|

上表中 move / copy 语义分别指： `T` 是 `_Owned` 修饰的类型（包括 `_Owned` 指针与 `_Owned struct`）和 `T` 是其它类型。

注：上表中的赋值操作的权限，可同样应用于函数的传参和返回场景。

#### 3.2.8. 借用左值表达式的成员访问

允许借用指针变量访问成员变量或调用成员函数，与标准 C 的箭头运算符一致：访问指针变量`p`的成员变量`field`的语法为`p->field`，调用指针变量`p`的成员方法`method()`的语法为`p->method()`。

##### 3.2.8.1. 访问成员变量

通过借用访问成员变量，表达式的类型取决于成员变量本身的类型。`p->field` 表达式的类型与`field`成员定义的类型相同。
如果 `p->field` 的类型是`T` 且没有 const 修饰，`o`是`T`类型的 lvalue，对于 `p->field` 表达式，有如下限制：
| | T是Copy语义 | T是Move语义 |
| ---- | ---- | ---- |
| p是immut借用 | p->field = expr; 不允许 | p->field = expr; 不允许 |
| | o = p->field; 允许 | o = p->field; 不允许|
| p是mut借用 | p->field = expr; 允许 | p->field = expr; 不允许 |
| | o = p->field; 允许 | o = p->field; 不允许|

上表中 move / copy 语义分别指： `T` 是 `_Owned` 修饰的类型和 `T` 是其它类型。如果 `p->field` 有 const 修饰，则 `p->field = expr;` 也不允许。

注：上表中的赋值操作的权限，可同样应用于函数的传参和返回场景。

##### 3.2.8.2. 调用成员函数

通过借用调用成员函数，即 `p->method()` 的场景，实参和形参之间的规则如下：

|           | void method(const This * _Borrow this) | void method(This * _Borrow this) |     |
| --------- | ------------------------------------- | ------------------------------- | --- |
| p是immut借用 | 允许                                    | 不允许，immut借用不能创建出mut借用           |     |
| p是mut借用   | 允许，允许从mut借用创建immut借用                  | 允许                              |     |

举例来说：
```C
void int ::method1(const This *_Borrow this) {}
void int ::method2(This *_Borrow this) {}

void test() {
  int local = 5;
  const int *_Borrow p1 = &_Const local;
  int *_Borrow p2 = &_Mut local;
  p1->method1(); // ok: 形参类型和实参类型一致，都是不可变借用
  p1->method2(); // error: 形参是可变借用类型，实参是不可变借用类型，不可变借用不能创建出可变借用
  p2->method1(); // ok: 形参是不可变借用类型，实参是可变借用类型，允许从可变借用创建出不可变借用
  p2->method2(); // ok: 形参类型和实参类型一致，都是可变借用
}

int main() {
  test();
  return 0;
}
```

#### 3.2.9. 借用的类型转换

1. 对于任意类型 T，如果 T 实现了 _Trait TR，则允许指向类型 T 的借用向上转型为指向类型 TR 的借用；反过来，从类型 TR 的借用往类型 T 借用的转换，是不允许的。
```C
#include <stdio.h>

_Trait TR { void print(This * _Borrow this); };
void int ::print(int *this) { printf("%d\n", *this); }

_Impl _Trait TR for int;

void test() {
  int x = 10;
  int *_Borrow r = &_Mut x;
  _Trait TR *_Borrow p = r; // ok: 支持 int* 类型的借用向上转型为 _Trait TR* 类型的借用
  p->print();
  int *_Borrow px = (int *_Borrow)p; // error: 禁止 _Trait TR* 向下转型
}

int main() {
  test();
  return 0;
}
```

2. 允许指向 T 的可变借用隐式转换为指向 void 类型的可变借用，以及指向 T 的不可变借用隐式转换为指向 void 类型的不可变借用。对于这样的转换，非安全区总是允许，安全区要求 `T` 满足 `is_trivial_data`。反过来从类型 void 的借用往类型 T 借用的转换只能在非安全区显式进行。其他指向类型不同的借用指针之间的类型转换均不允许。

```C
void test() {
  int x = 10;
  int *_Borrow r = &_Mut x;
  void *_Borrow p = r; // ok: 允许 T *_Borrow 隐式转换为 void* _Borrow
  int *_Borrow t1 = p; // error: 不允许隐式转为 T *_Borrow 类型
  int *_Borrow t2 = (int *_Borrow)p; // ok：允许强制转换为 T *_Borrow 类型
}

int main() {
  test();
  return 0;
}
```

3. 只允许在非安全区进行 `T * _Borrow` 和 `T *` 之间的转换。从 `T * _Borrow p` 转到 `T * q` 是对 `p` 的一次使用（影响 `p` 的 NLL 计算），后续对 `q` 的操作不影响 `p` 的 NLL 计算。从 `T * q` 转到 `T * _Borrow p` 等效于 `p = &_Mut *q` (当类型 `T` 带 `const` 修饰时等效于 `p = &_Const *q`)。
```C
int main() {
  int x = 0;
  int *r = &x;
  int *_Borrow p = (int *_Borrow)r; // ok: 非安全区允许 T * _Borrow 和 T * 之间的转换
  int *q = p; // error: 类型转换必须是显式的，禁止隐式类型转换
  _Safe { int *_Borrow p2 = (int *_Borrow)r; } // error: 安全区禁止 T * _Borrow 和 T * 之间的转换
  return 0;
}
```

4. 不允许在 `T *_Owned` 和 `T *_Borrow` 指针之间使用 C 风格强制类型转换

```C
int *_Owned test(int *_Owned p) {
  int *_Borrow q = (int *_Borrow) p; // error: 应当使用 &_Mut *p 代替强制类型转换
  int *_Owned r = (int *_Owned) q; // error: 不能通过强制类型转换从 T *_Borrow 创建一个 T *_Owned 副本
  return r;
}
```

5. 可变借用 `T *_Borrow` 类型可被隐式 reborrow 得到不可变借用 `const T *_Borrow` 类型或 `const void *_Borrow` 类型（转为 `const void *_Borrow` 时，非安全区总是允许，安全区要求 `T` 满足 `is_trivial_data`）。不允许在可变借用和不可变借用之间进行强制类型转换。

以下场景可发生可变借用到不可变借用的隐式转换：
  1. 变量的初始化与赋值
  2. 函数调用表达式传参
  3. 函数的返回语句

```C
void foo(const int *_Borrow);
void bar(const void *_Borrow);

void test1() {
  int a = 1;
  int *_Borrow p = &_Mut a;
  const int *_Borrow q = p; // ok
  q = p; // ok
  foo(p); // ok
  const void *_Borrow v = p; // ok
  bar(p); // ok
}

const int *_Borrow test2(int *_Borrow p) {
  return p; // ok
}
```

```C
#include <stdio.h>

int main() {
  int local = 10;
  int *_Borrow p = &_Mut local;
  const int *_Borrow b = (const int *_Borrow)p; // error: 不允许将可变借用强制转换为只读借用
  printf("%d\n", *b);  // 读取 b
  *p = 1;              // 修改 p (如果转换被允许,这会违反借用规则)
  printf("%d\n", *b);  // 再次读取 b

  const int *_Borrow c = &_Const local;
  int *_Borrow m = (int *_Borrow)c; // error: 不允许将只读借用强制转换为可变借用
  *m = 20;  // 如果转换被允许,这会违反const安全性

  return 0;
}
```

6. 允许在变量初始化、变量赋值、函数传参和返回、分支判断语句和三元表达式的条件中将 _Borrow 指针隐式转换为 _Bool 使用。不允许在 `switch` 语句的条件中将 _Borrow 指针作为 _Bool 使用。

```c
void f1(int *_Borrow _Nullable p) {
  _Bool flag = p; // ok, 等价于 _Bool flag = p != nullptr;
}
void f2(int *_Borrow _Nullable p, _Bool flag) {
  flag = p; // ok, 等价于 flag = p != nullptr;
}
void use(_Bool);
void f3(int *_Borrow _Nullable p) {
  use(p); // ok, 等价于 use(p != nullptr);
}
_Bool f4 (int *_Borrow _Nullable p) {
  return p; // ok, 等价于 return p != nullptr;
}
void f5(int *_Borrow _Nullable p) {
  if (p) { // ok, 等价于 p != nullptr
  }
  while (p) { // ok, 等价于 p != nullptr
  }
  do {
  } while (p); // ok, 等价于 p != nullptr

  for (;p;) { // ok, 等价于 p != nullptr
  }
  switch (p) { // error
  default:
    break;
  }
  int x = p ? 2 : 1; // ok, 等价于 p != nullptr ? 2 : 1;
}
```

7. 不可变借用指针直接或间接指向的借用指针，如果中间不经过裸指针，则都被视作不可变借用。

```c
void test() {
  int a = 1;
  int *_Borrow p = &_Mut a;
  int *_Borrow const *_Borrow q = &_Const p;
  **q = 2; // error
  int *_Borrow r2 = *q; // error
  int tmp = **q; // ok
}
```

#### 3.2.10. 借用的其它规则

除了上面的那些规则，对于借用，我们还有如下规则：
1. 在安全区内，对全局变量与静态变量只允许取只读借用，不允许取可变借用。这是为了保证安全性，因为对于全局变量与静态变量，我们无法在函数签名中跟踪哪个函数读取了它们，哪个函数修改了它们。

```C
int g;

_Safe void test() {
  const int * _Borrow p1 = &_Const g; // ok: 对全局变量取不可变借用
  int *_Borrow p2 = &_Mut g; // error: 不允许对全局变量取可变借用
}
```

2. 借用左值表达式在使用前必须初始化。详细规则在[3.8. 初始化分析](#38-初始化分析)章节中介绍。
```C
void test() {
  int *_Borrow p; 
  use(p); // error: 必须初始化
}

int main() {
  test();
  return 0;
}
```

3. 不能声明全局变量与静态变量为借用类型。
```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

int g = 5;
int *_Borrow p = &_Mut g; // error: 借用左值表达式不允许是全局变量
void test() { int *_Borrow p = &_Mut g; }

int main() {
  test();
  return 0;
}
```

4. 不允许对函数取借用，不允许 `_Borrow` 修饰函数指针类型。

```c
void foo(void) {}
void bar(void) {
  void (*_Borrow p)(void); // error: 不允许 `_Borrow` 修饰函数指针类型
  (void) &_Mut foo; // error: 不允许对函数取借用
  (void) &_Const foo; // error: 不允许对函数取借用
}
```

5. union 的成员不允许是借用类型。
```C
union U {
  int *_Borrow p; // error: 借用指针不允许作为 union 成员
};

int main() { return 0; }
```

6.  允许对借用类型使用 `sizeof`、`alignof`操作符，并且借用类型的 `sizeof`、`alignof`结果与裸指针类型的结果一致。

7. 没有 `_ArrayElem` 修饰的借用指针不支持下标运算、算术运算。关于 `_Borrow _ArrayElem` 允许的操作（下标、算术、比较等），详见 [3.4.1.2 节](#3412-_borrow-_arrayelem-指针)。

8. 允许相同类型（可以忽略指向类型顶层的 `const` `volatile` `restrict` 修饰符）的借用指针之间，使用比较运算符 `==`、`!=`、`>`、`<`、`>=`、`<=`。

9.  允许对借用类型使用一元的`&`（取地址、获得裸指针）、`&_Const`（取不可变借用）、`&_Mut`（取可变借用）、`!`（判断指针是否为空）及二元的`&&`（逻辑与）、`||`（逻辑或）运算符。

10.  不允许对借用类型使用一元的`-`（取负数）、`~`（按位取反），也不允许对借用类型使用二元的`&`（按位与）、`|`（按位或）、`<<`（左移）、`>>`（右移）运算符。

### 3.3. Take

前面的章节介绍了如何用 `_Owned` 管理资源，以及如何用 `_Borrow` 临时访问对象。Take 补充了通过指针转移内层所有权的方式。调用者把对象的地址传给函数，由被调用方接收该对象所持有的所有权，并负责释放资源或继续转移其所有权。

#### 3.3.1. 特性简介

##### 3.3.1.1. Take 的作用

在毕昇C中，不能很好地表达「通过指针转移内层所有权」的能力，主要原因有两点：

1. `_Borrow` 借用不转移内层所有权：不能通过 `_Borrow` 指针修改内层指针的所有权状态，被调用方无法经借用释放内层指针；即使在被调用方内通过 `safe_swap` 交换走了内层指针的所有权，调用方无从得知“内层指针所有权已被转移”这一事实。
2. `_Owned` 指针不能指向栈变量：对于 `int *_Owned p` 这样的所有权指针栈变量，无法通过取地址得到 `int *_Owned *_Owned` 二级所有权指针。

通过引入 `_Take` 指针形参类型，支持「通过指针转移内层所有权」的传参能力。

```c
#include "bishengc_safety.hbs"
_Safe void release(int *_Owned *_Take pp) {
    safe_free((void *_Owned)*pp);
}

_Safe void example(void) {
    int *_Owned p = safe_malloc(42);
    release(&_Take p);
    // p 的所有权已转移。
}
```

##### 3.3.1.2. Take 的定义及 Take 操作符

Take 通过 `_Take` 指针形参和 `&_Take` 操作符配合使用。

1. 在函数声明中，`T *_Take p` 表示 `p` 指向一个 `T` 类型的对象。被调用方可以通过 `p` 转移该对象所持有的所有权。
2. 在函数调用中，如果 `e` 是类型为 `T` 且可以取地址的左值，`&_Take e` 取得 `e` 的地址，结果的类型为 `T *_Take`。`e` 的所有权在调用结束后都被转移。

`&` 和 `_Take` 之间可以有空格。本手册统一使用 `&_Take` 的写法。

Take 转移的所有权由表达式的所有权成员决定。`e` 的所有权成员集合递归定义如下：

- 如果 `e` 是非指针的非复合类型，`e` 没有所有权成员；
- 如果 `e` 是裸指针或借用指针类型，`e` 没有所有权成员；
- 如果 `e` 是所有权指针类型，`e` 的所有权成员集合为 `{e}`；
- 如果 `e` 是 `_Take` 指针类型，`e` 的所有权成员集合为 `*e` 的所有权成员集合；
- 如果 `e` 是结构体类型，`e` 的所有权成员集合为其所有字段的所有权成员集合的并集；
- 如果 `e` 是联合体类型，`e` 没有所有权成员；
- 如果 `e` 是数组类型，`e` 的所有权成员集合为其所有元素的所有权成员集合的并集。

一个表达式的全部所有权即其所有权成员集合。本章后续内容中的“所有权成员”均按上述定义理解。

#### 3.3.2. `_Take` 指针类型

1. `_Take` 关键字仅被允许修饰指针类型，`_Take` 指针的指向类型可以是除 `_Take` 指针类型以外的任意合法毕昇C类型。

```c
int *_Owned *_Take                    // ok: 指向所有权指针
int *_Owned _Nullable *_Take          // ok: 指向可空所有权指针
int *_Owned *_Owned _Nullable *_Take  // ok: 指向多级指针
int *_Take                            // ok: 指向 int
struct S *_Take                       // ok: 指向结构体
int *_Owned _ArrayElem *_Take         // ok: 指向 _ArrayElem 指针
int *_Borrow *_Take                   // ok: 指向借用指针
int * *_Take                          // ok: 指向裸指针
int _Take                             // error: _Take 关键字必须修饰指针类型
int *_Owned _Nullable *_Take *_Take   // error: _Take 指针不能指向 _Take 指针
```

2. `_Take` 关键字只能用于函数（含函数指针）的形参类型，只能用于修饰最外层的指针类型，不能用于其他地方。

不能用于其他地方包括：
- 结构和联合体成员
- 泛型实参
- 变量声明
- 强制转换
- 指针数组

```c
void f1(int *_Owned *_Take ptr);     // ok
void f2(int *_Borrow *_Take ptr);    // ok
void f3(int *_Take ptr);             // ok: 指向非指针类型

int *_Owned *_Take r;                // error: 不能用于声明变量
_Safe int *_Owned *_Take f(void);    // error: 不能用于返回类型
struct S { int *_Owned *_Take p; };  // error: 不能用于结构体成员
union U { int *_Take p; }; // error: 不能用于联合体成员

void foo1(int *_Owned _Nullable *_Take);           // ok
void foo2(int *_Owned _Nullable *_Take *);         // error: 最外层是裸指针
void foo3(int *_Owned _Nullable *_Take *_Borrow);  // error: 最外层是借用指针
void foo4(int *_Owned _Nullable *_Take *_Owned);   // error: 最外层是所有权指针

void bar<T>(T t);
void fn(int *_Take p) {
    bar<int *_Take>(p);  // error: 不能用于泛型实参中
}

void take(int *_Take);
void fn1(int *_Take p) {
  take((int *_Take) p); // error: 不能用于强制转换中
  (void)(int *_Take)p; // error: 不能用于强制转换中
  (void)sizeof(int *_Take); // error: 不能直接用于 sizeof 中
}

void fn2(int *_Take p[2]);  // error: 不能用于指针数组上
void fn3(int (*_Take p)[2]); // ok: 数组指针可以
```

3. `_Take` 关键字与 `_Borrow`, `_Owned`, `_ArrayElem` 不能出现在指针同一层

```c
void fn(int *_Take _Borrow); // error: _Take 不能和 _Borrow 在指针同一层
void fn1(int *_Take _Owned); // error: _Take 不能和 _Owned 在指针同一层
void fn2(int *_Take _ArrayElem); // error: _Take 不能和 _ArrayElem 在指针同一层
```

4. `_Take` 关键字只能和 `_Nonnull` 出现在指针同一层，`_Take` 关键字与 `_Nullable` 不能出现在指针同一层

```c
void fn(int *_Take _Nullable); // error: _Take 不能和 _Nullable 在指针同一层
void fn(int *_Take _Nonnull);  // ok
```

5. `_Take` 是[粘性类型限定符](#395-粘性非粘性的限定符与-attribute)。同一函数的多个声明中，对应形参是否带 `_Take` 按以下规则判断。

   - 同为 `_Safe` 声明，或同为 `_Unsafe` 声明时，对应形参必须同时带 `_Take` 或同时不带 `_Take`，并满足 [3.9 节的类型兼容规则](#39-类型兼容)。
   - 混合声明必须满足 [unsafe-safe 精化关系](#3754-unsafe-safe-精化关系)。如果 `_Safe` 声明的形参带 `_Take`，`_Unsafe` 声明的对应形参可以是裸指针。如果 `_Unsafe` 声明的形参带 `_Take`，`_Safe` 声明的对应形参也必须带 `_Take`。该规则与声明顺序无关。

```c
_Unsafe void f1(int *p);
_Safe void f1(int *_Take p);   // ok

_Unsafe void f2(int *_Take p);
_Safe void f2(int *p);         // error: _Safe 声明缺少 _Take

_Safe void f3(int *_Take p);
_Safe void f3(int *p);         // error: 两个 _Safe 声明的形参类型不兼容

_Unsafe void f4(int *_Take p);
_Unsafe void f4(int *p);       // error: 两个 _Unsafe 声明的形参类型不兼容
```

#### 3.3.3. `_Take` 指针形参的使用

对于接受 `_Take` 指针作为形参的函数，在其函数体内会转移走 `_Take` 指针的全部所有权。`_Take` 指针在作为函数定义的形参时，适用以下规则：

1. 对 `_Take` 指针形参 `p`，在每条返回路径上，`p` 所指对象的所有权成员都必须处于 `Null` 或 `Moved` 状态。

```c
#include "bishengc_safety.hbs"

void good(int *_Owned *_Take ptr) {
    safe_free((void *_Owned)*ptr);
}
// ok: *ptr 在所有路径上为 Moved 状态

void bad(int *_Owned *_Take ptr, int cond) {
    if (cond) {
        safe_free((void *_Owned)*ptr);
    }
}
// error: *ptr 在 else 分支返回路径上为 Owned 状态

struct S {
    int *_Owned l;
    int *_Owned r;
};

void fn(struct S *_Take ptr) {
    safe_free((void *_Owned)ptr->l);
}
// error: ptr->r 处于 Owned 状态

void foo(struct S *_Take ptr) {
    safe_free((void *_Owned)ptr->l);
    safe_free((void *_Owned)ptr->r);
}
// ok: ptr 中的所有权成员都是 Moved 状态

void bar(int *_Owned _Nullable *_Take ptr) {
    if (*ptr == nullptr)
        return; // ok: *ptr 状态为 Null
    safe_free((void *_Owned _Nullable)*ptr); // ok: *ptr 处于 Moved 状态
}
```

2. 对 `_Take` 指针形参 `p`，不允许通过 `p` 来访问其所有权成员的成员。但是可以通过将对应的所有权成员赋值给一个变量，再通过变量来使用；或者将 `p` reborrow为借用指针，再通过借用指针来使用。

```c
#include "bishengc_safety.hbs"

void foo(int *_Owned *_Owned *_Take p) {
    // *p 是所有权成员
    (void)**p;            // error: 不能通过 p 来访问其所有权成员的成员
    int *_Owned p1 = **p; // error: 不能通过 p 来访问其所有权成员的成员
    **p = nullptr;        // error: 不能通过 p 来访问其所有权成员的成员
    int x = ***p;         // error: 不能通过 p 来访问其所有权成员的成员
    ***p = 1;             // error: 不能通过 p 来访问其所有权成员的成员

    int *_Owned *_Owned p3 = *p; // ok: 读所有权成员，所有权转移至 p3
    safe_free((void *_Owned)*p3); // 释放 *p3 的所有权
    safe_free((void *_Owned)p3);  // 释放 p3 的所有权
}

void consume(int *_Owned *_Owned);

void bar(int *_Owned *_Owned *_Take p) {
    int *_Owned *_Owned *_Borrow p1 = &_Mut *p; // ok: reborrow 为可变借用
    int y = ***p1;                // ok: 通过可变借用来访问
    consume(*p);
}

void use(const int *_Borrow);

void fn(int *_Take p) {
    const int *_Borrow r = &_Const *p;
    *p = 1;  // error: r在后续被使用, *p 赋值产生借用冲突
    use(r);
}
```

3. 对 `_Take` 指针形参 `p`，如果通过 `p` 来访问其（直接或间接）成员 `x`，访问路径（包括 `x` 自己）上不经过所有权成员，且 `x` 自己的所有权成员集合为空，那么通过 `p` 对 `x` 的访问视为通过可变借用对 `x` 的访问。

```c
struct S { int x; int *_Borrow q1; int *_Owned q2; };

void use(int *_Owned q);

void foo1(struct S *_Take p1, struct S *_Take p2) {
    int a = p1->x;      // ok: 视为通过可变借用访问 x
    p1->x = a + 1;      // ok: 通过可变借用写入普通成员 x
    p1->q1 = p2->q1;    // error: p1->q1 是二级借用，不能赋值
    use(p1->q2);
    use(p2->q2);
}

void foo2(struct S *_Take p2) {
    int b = *(p2->q2);  // error: p2->q2 是一个所有权成员，不能通过 p2 访问其成员（解引用）
    use(p2->q2);
}

void set(int *_Borrow q) {
    *q = 1;
}

void foo3(struct S *_Take p) {
    set(&_Mut p->x);     // ok: 对普通成员 x 取可变借用并传给 set
    use(p->q2);
}

void foo4(int *_Take p) {
    *p = 1;              // ok: 直接写入所指的普通 int
    int *_Borrow q = &_Mut *p; // ok: 将所指的 int 再借用为可变借用
    set(q);
}
```

4. `_Take` 指针形参不能作为返回借用的来源。不能直接返回通过 `_Take` 形参取得的内层 `_Borrow` 指针，也不能返回从该内层指针再借用得到的指针。

```c
const int *_Borrow inner(const int *_Borrow *_Take p, const int *_Borrow q) {
    return *p; // error: 不能返回通过 p 取得的内层借用
}

const int *_Borrow reborrow_inner(const int *_Borrow *_Take p, const int *_Borrow q) {
    return &_Const **p; // error: 不能返回从内层借用再借用得到的指针
}


const int *_Borrow return_borrow(int *_Take p, const int *_Borrow q) {
    return q; // ok: 返回来自借用形参 q 的指针
}
```

根据 [3.2.5. 函数原型中包含借用类型](#325-函数原型中包含借用类型) 的规则 1，返回 `_Borrow` 指针的函数必须有借用类型的形参。`_Take` 形参所指对象中的借用（包括借用指针字段）不计入这项要求。若形参列表中的借用只出现在 `_Take` 指针内部，函数的返回类型就不能是 `_Borrow` 指针。

```c
const int *_Borrow missing_borrow_param(const int *_Borrow *_Take p); // error: 缺少借用形参
```

5. `_Take` 指针形参可用于传参。允许将一个函数 `f1` 的 `_Take` 指针形参 `p` 作为实参，传递给另一个具有相同类型形参的函数 `f2`。调用前，`p` 所指对象的每个所有权成员都必须处于 `Null` 或 `Owned` 状态，不能处于 `Moved` 或未初始化状态。对 `f2` 的调用结束后，这些成员均处于 `Moved` 状态。

```c
void take(int *_Owned _Nullable *_Take p);
void consume(int *_Owned _Nullable p);

void fn1(int *_Owned _Nullable *_Take p) {
  take(p); // ok: *p 处于 Owned 或 Null 状态
}

void fn2(int *_Owned _Nullable *_Take p) {
  consume(*p);
  *p = nullptr;
  take(p); // ok: *p 已重新赋值，处于 Null 状态
}

void fn3(int *_Owned _Nullable *_Take p) {
  consume(*p);
  take(p); // error: *p 的所有权已转移，处于 Moved 状态
}

void fn4(int *_Owned _Nullable *_Take p) {
  take(p);
  take(p); // error: 第一次转传后，*p 已处于 Moved 状态
}

struct Pair {
  int *_Owned _Nullable first;
  int *_Owned _Nullable second;
};

void take_pair(struct Pair *_Take p);

void fn5(struct Pair *_Take p) {
  consume(p->first);
  take_pair(p); // error: p->first 的所有权已释放，不能转传整个结构体的所有权
}
```

6. 转传 `p` 时，`p` 在本次调用期间冻结。同一次调用中，其他实参不能再使用 `p` 或 `*p`；函数调用返回后，`p` 的冻结状态解除。

```c
_Safe void take_owned(int *_Owned _Nullable *_Take q, int *_Owned _Nullable o);

_Safe void fn(int *_Owned _Nullable *_Take p) {
  take_owned(p, *p); // error: p 进入冻结状态，不能使用*p
}

_Safe void take_Borrow(int *_Owned _Nullable *_Take q, int *_Owned _Nullable *_Borrow o);

_Safe void fn1(int *_Owned _Nullable *_Take p) {
    take_Borrow(p, &_Mut *p); // error: p 进入冻结状态，不可再对 *p 取借用
}
```

7. 将 `_Take` 指针形参转传给另一个 `_Take` 形参时，实参必须直接引用 `_Take` 指针形参。

- 可以用普通括号或 `_Safe` / `_Unsafe` 括号包装该形参。
- 语句表达式、逗号表达式、条件表达式和 `_Generic` 选择表达式均不能用来转传该形参。

```c
  fn(p);                         // ok
  fn(((p)));                     // ok
  fn(_Unsafe(p));                // ok
  fn(({ side(); p; }));          // error: 实参是语句表达式，p 只出现在末尾表达式中
  fn((side(), p));               // error: 实参是逗号表达式，p 是右操作数
  fn(c ? p : q);                 // error: 实参是条件表达式，p 和 q 是两个分支的操作数
  fn(_Generic(0, int: p));       // error: 实参是 _Generic 选择表达式，p 是被选中的表达式
```

8. 禁止对 `_Take` 指针形参赋值，也不能将形参作为 `_Take` 指针返回，因为 `_Take` 不能修饰函数返回类型。在非安全区，可以按 [3.3.5. Take 的类型转换](#335-take-的类型转换) 的规则，将形参转换为 `_Bool` 或显式转换为允许的裸指针类型后返回。这些转换只读取形参的指针值，其所有权成员仍须满足第 1 条的要求。

```c
void foo(int *_Take p1, int *_Take p2) {
    p2 = p1;                  // error: 不能向 `_Take` 指针形参赋值
    int x = 10;
    p2 = &_Take x;            // error: 不能向 `_Take` 指针形参赋值
}

_Bool fn(int *_Take p) {
    return p;                 // ok: 隐式转换为 _Bool，等价于 p != nullptr
}

_Bool fn1(int *_Owned *_Take p) {
    return p; // error：p 内所有权成员状态为 Owned
}

int * fn3(int *_Take p) {
    return (int *)p;           // ok: 在非安全区显式转换为裸指针
}
```

#### 3.3.4. `_Take` 指针实参的使用

`_Take` 指针在作为函数调用的实参时，适用以下规则：

1. 对于类型为 `T` 的表达式 `e`，`&_Take e` 的类型为 `T *_Take`。此处要求表达式 `e` 是左值，与标准 C 中的取地址运算符 `&` 类似。

```c
void f1(int *_Owned *_Take);
void f2(int *_Borrow *_Take);

void foo(int *_Owned p, int x) {
    f1(&_Take p);         // ok
    f2(&_Take (&_Mut x)); // error: &_Mut x 不是左值
}
```

2. 表达式 `&_Take e` 的唯一使用方式是独立作为函数调用实参。

- 禁止非传参场景使用 `&_Take e`; 唯一特例是 `&_Take e` 可以直接作为 `sizeof` 表达式操作数

```c
void f1(int *_Owned *_Take);

void foo(int *_Owned p) {
    f1(&_Take p); // ok
}

void fn(int);

void bar(int *_Take p, int x) {
    (void)sizeof(&_Take x);         // ok
    (void)&_Take x;                 // error: 不是传参场景
    int t = *(&_Take x);            // error: 不能用于解引用
    fn(*(&_Take x));                // error: 在函数调用中，但仍不能用于解引用
    (void)sizeof(*(&_Take x));      // error: 取址用于解引用
    if (&_Take x) {}                // error: 不能用在 if 语句中
}
```

- 传参场景使用 `&_Take e` 表达式
    - 只允许直接使用 `&_Take e`，或者通过普通括号、`_Safe` / `_Unsafe` 括号包装；
    - 语句表达式、逗号、条件表达式和 `_Generic` 等均不能作为 `&_Take e` 传参的形式

```c
void fn(int *_Take p);
void side(void);
void test(int *_Take p, int *_Take q, int c) {
  int x = 10;
  fn(&_Take x);                   // ok
  fn((&_Take x));                 // ok
  fn(_Safe(&_Take x));            // ok
  fn(({ side(); &_Take x; }));    // error: 位于语句表达式中
  fn(_Generic(0, int: &_Take x)); // error: 位于 _Generic 中
  fn((0, &_Take x));              // error: 位于逗号表达式内部
  int x1 = 1, x2 = 2;
  fn(x ? &_Take x1 : &_Take x2);  // error: 位于三元表达式中
}
```

3. 对表达式 `e` 取 `_Take` 指针，要求 `e` 的所有权成员均处于 Null/Owned 状态，不能是 Moved 或者未初始化状态。

```c
#include "bishengc_safety.hbs"
struct S {
    int *_Owned p1;
    int *_Owned _Nullable p2;
};
_Safe void use_take(struct S *_Take);

_Safe void test(void) {
    struct S s = { safe_malloc(1), safe_malloc(2) };
    use_take(&_Take s);  // ok: s.p1 和 s.p2 都是 Owned 状态
}

_Safe void test1(void) {
    struct S s = { safe_malloc(1), nullptr };
    use_take(&_Take s);  // ok: s.p1 是 Owned 状态, s.p2 是 Null 状态
}

_Safe void test2(void) {
    struct S s = { safe_malloc(1), nullptr };
    safe_free((void *_Owned)s.p1);
    use_take(&_Take s);  // error: s.p1 是 Moved 状态
}

_Safe void test3(void) {
    struct S s;
    use_take(&_Take s);  // error: s 未初始化
}
```

4. `&_Take e` 要求 `e` 未处于冻结状态。取 `&_Take e` 后，`e` 进入冻结状态。以 `&_Take e` 为实参的函数调用返回后，`e` 的冻结状态解除，调用方的所有权分析将 `e` 中可跟踪的所有权成员标记为 `Moved`。

```c
#include "bishengc_safety.hbs"

struct S {
    int a;
    int *_Borrow b;
    int *_Owned c;
};

_Safe void foo(struct S *_Take p);
_Safe void bar(void) {
    int x = 1;
    struct S s = { x, &_Mut x, safe_malloc(1) };
    foo(&_Take s);
    // 调用结束后，s 本身的冻结状态解除
    int a = s.a;     // ok: s.a 不是所有权成员
    int b = *(s.b);  // ok: s.b 不是所有权成员
    int c = *(s.c);  // error: s.c 是所有权成员，处于 Moved 状态
}

_Safe void foo1(struct S *_Take p);
_Safe void foo2(struct S *_Take p, int *_Owned p2);
_Safe void foo3(struct S *_Take p, const struct S *_Borrow p2);
_Safe void foo4(const struct S *_Take p);

_Safe void bar1(void) {
    int x = 1;
    struct S s1 = { x, &_Mut x, safe_malloc(1) };
    struct S *_Borrow p = &_Mut s1;
    foo1(&_Take s1); // error: s1 处于冻结状态，不可取 _Take 指针
    int a = p->a;
}

_Safe void bar2(void) {
    int x = 1;
    struct S s2 = { x, &_Mut x, safe_malloc(2) };
    foo2(&_Take s2, s2.c); // error: 对 s2 取 _Take 指针后，s2 进入冻结状态，不可再传参 s2.c
}

_Safe void bar3(void) {
    int x = 1;
    struct S s3 = { x, &_Mut x, safe_malloc(3) };
    foo3(&_Take s3, &_Const s3); // error: 对 s3 取 _Take 指针后，s3 进入冻结状态，不可再取借用
}

_Safe void bar4(void) {
    int x = 1;
    const struct S s4 = { x, &_Mut x, safe_malloc(4) };
    foo4(&_Take s4); // ok: const 对象可以取 _Take 指针，结果保留 const 限定
}

struct S1 { int a; };
struct S2 {
  int *_Owned p1;
  struct S1 *_Owned p2;
};
_Safe void fn(struct S2 *_Take p);
_Safe void fun(void) {
  struct S2 s = { safe_malloc(1), safe_malloc((struct S1){2}) };
  fn(&_Take s);                     // 调用后，s 的所有权成员均处于 Moved 状态
  safe_free((void *_Owned)s.p1);     // error: s.p1 处于 Moved 状态
  safe_free((void *_Owned)s.p2);     // error: s.p2 处于 Moved 状态
  s.p1 = safe_malloc(3);             // ok: 可给 s.p1 重新分配所有权
  safe_free((void *_Owned)s.p1);
}
```

在非安全区，`*(&p)` 和 `p` 指代同一变量，`(&s)->member` 和 `s.member` 指代同一字段，`*(&(a[i]))` 和 `a[i]` 指代同一数组元素。经裸指针访问时，调用方的所有权分析可能无法识别原位置，因此漏记 `Moved` 状态。

```c
struct S { int *_Owned member; };
int *_Owned make(void);
void consume(int *_Owned);

void take(int *_Owned *_Take p) {
    consume(*p);
}

void pointer_direct(void) {
    int *_Owned p = make();
    take(&_Take p); // 调用后，p 处于 Moved 状态
}

void pointer_through_raw(void) {
    int *_Owned p = make();
    take(&_Take *(&p));
} // 误报：p 的所有权已转移，编译器仍报告 p 未释放或移走

void field_direct(struct S s) {
    take(&_Take s.member); // 调用后，s.member 处于 Moved 状态
}

void field_through_raw(struct S s) {
    take(&_Take (&s)->member);
    consume(s.member); // 漏报：s.member 已转移，再次消费是错误的
}

void array_direct(void) {
    int *_Owned a[2] = { make(), make() };
    for (int i = 0; i < 2; ++i)
        take(&_Take a[i]);
    // 循环结束后，数组 a 处于 Moved 状态
}

void array_through_raw(void) {
    int *_Owned a[2] = { make(), make() };
    for (int i = 0; i < 2; ++i)
        take(&_Take *(&(a[i])));
} // 误报：a 的元素已被消费，编译器仍报告 a 未释放或移走
```

5. 可以对满足取址条件的 `const` 变量取 `&_Take`。得到的 `_Take` 指针保留所指类型的 `const` 限定。用字符串字面量初始化的字符数组变量，也可以取 `&_Take`。字符串字面量本身受单独的限制：禁止对它整体或通过解引用、下标访问得到的字符取 `&_Take`。

```c
_Safe void read_array(const char (*_Take p)[3]);
_Safe void read_char(const char *_Take p);
_Safe void take_array(char (*_Take)[3]);
_Safe void take_char(char *_Take);

_Safe void fn(void) {
  const char text[3] = "xy";
  read_array(&_Take text);       // ok: 保留数组元素的 const 限定
  read_char(&_Take text[0]);     // ok: 对数组变量中的 const 字符取址
}

_Safe void foo(void) {
  take_array(&_Take "xy");       // error: 对字符串字面量整体取址
  take_char(&_Take *"xy");       // error: 对字符串字面量中的字符取址
  take_char(&_Take "xy"[0]);     // error: 通过下标访问字符串字面量
}
```

6. `_Take` 指针不能传给可变参数函数的 `...` 部分，包括已有 `_Take` 形参 `p` 和新构造的 `&_Take e`。

```c
void bar(int n, ...);

void foo(int *_Take p) {
  int x = 0;
  bar(0, p);        // error: Take 形参不能传给可变参数
  bar(0, &_Take x); // error: Take 取址表达式不能传给可变参数
}
```

#### 3.3.5. Take 的类型转换

1. 允许在变量初始化、变量赋值、函数传参和返回、分支判断语句和三元表达式的条件中将 `_Take` 指针隐式转换为 _Bool 使用。不允许在 switch 语句的条件中将 `_Take` 指针作为 `_Bool` 使用。

```c
void fn1(int *_Take p) {
    _Bool flag = p; // ok 等价于 _Bool flag = p != nullptr;
}

void fn2(int *_Take p, _Bool flag) {
    flag = p; // ok 等价于 flag = p != nullptr;
}

void use(_Bool);
void fn3(int *_Take p) {
    use(p);
}

_Bool fn4 (int *_Take p) {
  return p; // ok, 等价于 return p != nullptr;
}

void fn5(int *_Take p) {
  if (p) { // ok, 等价于 p != nullptr
  }
  while (p) { // ok, 等价于 p != nullptr
  }
  do {
  } while (p); // ok, 等价于 p != nullptr

  for (;p;) { // ok, 等价于 p != nullptr
  }
  switch (p) { // error
  default:
    break;
  }
  int x = p ? 2 : 1; // ok, 等价于 p != nullptr ? 2 : 1;
}
```

2. `_Take` 指针与 `_Borrow`/`_Owned` 指针之间不允许隐式/显式类型转换。

```c
void convert(int *_Take p, int *_Borrow b, int *_Owned o) {
    (void)(int *_Borrow)p; // error: 不能将 _Take 指针强制转换为 _Borrow 指针
    (void)(int *_Owned)p;  // error: 不能将 _Take 指针强制转换为 _Owned 指针
}
```

3. 只允许在非安全区进行 `T *_Take` 到 `T*` 的显式类型转换，不允许隐式类型转换，安全区不允许隐式/显式类型转换。
不允许 `T*` 到 `T *_Take` 的隐式/显式类型转换。

```c
void fn(int *_Take);

void bar(int *_Take p, int * q) {
  int* q1 = (int *)p;                // ok: 允许在非安全区进行 T *_Take 到 T* 的显式类型转换
  int* q2 = p;                       // error: 不允许 T *_Take 到 T* 的隐式类型转换
  _Safe { int* q3 = (int*)p; }       // error: 安全区不允许 T *_Take 到 T* 的类型转换

  fn(q);                  // error: 不允许 T* 到 T *_Take 的隐式类型转换
  fn((int *_Take)q);      // error: 不允许 T* 到 T *_Take 的显式类型转换
}

_Safe void foo(int *_Take p) {
    int *q = (int *)p;   // error: 安全区内不允许进行 T *_Take 到 T* 的显式转换
}
```

4. 不允许 `T *_Take` 隐式转换为 `void *_Take`。

```c
void foo(void *_Take);

void fn(int *_Take p) {
    foo(p); // error
}
```

5. `_Take` 指针类型之间的转换允许指向类型的 `const`、`volatile` 限定不同。添加限定符的转换（如 `T *_Take` 转为 `const T *_Take`）是安全的；丢弃限定符的转换（如 `const T *_Take` 转为 `T *_Take`）只产生丢弃限定符的警告，不阻止程序生成。如果被调用方通过转换后的指针写入只读存储区中的对象，行为未定义，可能导致段错误。

```c
const int g = 1;

void f(int *_Take p) {
    *p = 2;
}

void h(void) {
    f(&_Take g); // warning: passing 'const int *_Take' to parameter of type 'int *_Take' discards qualifiers
}

void use1(const int *_Take p);
void h1(int *_Take p) {
    use1(p); // ok: 添加 const 限定
}

void use2(int *_Take p);
void h2(const int *_Take p) {
    use2(p); // warning: passing 'const int *_Take' to parameter of type 'int *_Take' discards qualifiers
}
```

#### 3.3.6. Take 的其他规则

1. 在安全区内，对全局变量与静态变量不允许取 `&_Take`

```c
int g;

_Safe void fn(int *_Take);

_Safe void test(void) {
    fn(&_Take g); // error: 安全区内不允许对全局变量取 &_Take
}
```

2. 如果对象的访问路径可追溯到 `_Borrow` 指针，`&_Take` 不能转移该对象的所有权成员。

在非安全区，编译器在访问路径上的裸指针处停止追溯借用来源。例如，`*(&*p)` 与 `*p` 指代同一对象。`&*p` 的类型是裸指针，因此外层解引用不会触发从借用对象移出所有权的诊断。经裸指针转移所有权时，程序需自行保证后续使用和释放正确。

```c
void foo(int *_Owned *_Take);

void fn(int *_Owned *_Borrow p) {
    foo(&_Take *p); // error: `_Take` 不能转移所有权成员 *p
}

struct S {
    int *_Owned p;
};

void foo1(struct S *_Take);

void fn1(struct S *_Borrow p) {
    foo1(&_Take *p); // error: struct S 内部包含所有权成员
}

void take_through_raw(int *_Owned *_Borrow p) {
    foo(&_Take *(&*p)); // 不触发借用来源诊断
}

void take_member_through_raw(struct S *_Borrow p) {
    foo(&_Take (&*p)->p); // 不触发借用来源诊断
}
```

3. 不允许对函数取 `&_Take`, 不允许 `_Take` 修饰函数指针类型

```c
void foo(void) {}

void bar(void) {
  void (*_Take p)(void); // error: 不允许 `_Take` 修饰函数指针类型
  (void) &_Take foo; // error: 不允许对函数取 _Take 指针
}
```

4. `_Take` 不能与 `__attribute__((ensure_init))` 或 `__attribute__((ensure_init_if_ret(arg)))` 出现在指针的同一层。

```c
int fn1(int *_Take __attribute__((ensure_init_if_ret(0))) p); // error
void fn2(int *_Take __attribute__((ensure_init)) p); // error
```

5. 不允许对 `_Take` 指针使用一元的 `&`（取地址、获得裸指针）、`&_Const`（取不可变借用）、`&_Mut`（取可变借用）、`&_Take`

6. 允许相同类型（可以忽略指向类型顶层的 const volatile restrict 修饰符）的 `_Take` 指针之间，使用比较运算符 ==、!=、>、<、>=、<=。

7. 不允许对 `_Take` 指针使用一元的 `-`（取负数）、`~`（按位取反），也不允许对 `_Take` 指针使用二元的 `&`（按位与）、`|`（按位或）、`<<`（左移）、`>>`（右移）运算符。

8. 允许对 `_Take` 指针使用 `!`（判断指针是否为空）及二元的 `&&`（逻辑与）、`||`（逻辑或）运算符。

9. `_Take` 指针不支持下标运算、算术运算。

### 3.4. 数组与安全指针

数组和指针运算是系统编程语言中重要的语言特性，广泛使用于各类程序中。但是 C 语言中指针类型不区分指向数组元素的指针与指向单个对象的指针，因此 C 无法阻止对指向单个对象的指针进行指针运算。这会导致一些本可以在语言层面发现并阻止的越界行为漏到运行时。

毕昇C 引入了 `_ArrayElem` 关键字用于表达指向数组元素的安全指针。没有 `_ArrayElem` 修饰的安全指针不能进行指针运算与取下标 `[]`。有了 `_ArrayElem`，毕昇C 中所有指向数组的安全指针都可以在类型上与指向单个对象的指针区分开，阻止用户误用指针运算导致越界。

除此之外，毕昇C 将 C 的数组退化规则进行了修改，使数组在使用过程中可少写显式取借用与类型转换，改善其易用性。

#### 3.4.1. 指向数组元素的安全指针

毕昇C 引入了 `_ArrayElem` 关键字作为类型限定符，表明所标注的指针指向数组元素。
`_ArrayElem` 必须加在已有 `_Owned` 或 `_Borrow` 标注的指针上，不能加在裸指针上，也不能加在非指针类型上。
`_ArrayElem` 与 `_Owned`/`_Borrow` 的相对顺序无关，可以加在 `_Owned`/`_Borrow` 前面，也可以加在后面。本手册所有示例都使用将 `_ArrayElem` 后置的写法。

```c
int * _Owned _ArrayElem p1; // ok, _Owned _ArrayElem 指针是指向数组的带所有权的指针
int * _Borrow _ArrayElem p2; // ok, _Borrow _ArrayElem 指针是指向数组元素的借用指针
int * _ArrayElem p3; // error, _ArrayElem 不能加在裸指针上
```

需要注意的是，`_ArrayElem` 仅用于区分指向单个对象的指针与指向数组元素的指针，并不记录数组长度。因此毕昇C 不对 `_ArrayElem` 指针的运算与解引用做越界检查，安全区同样不提供空间内存安全保证，越界访问需由用户自行避免。

##### 3.4.1.1. `_Owned _ArrayElem` 指针

`_Owned _ArrayElem` 修饰的指针表示指向数组的带所有权的指针。除非明确说明或单独列出 `_Owned _ArrayElem` 的情况，否则 [3.1 节](#31-所有权) 中对 `_Owned` 指针的规则同样适用于 `_Owned _ArrayElem`。

**分配与释放**

`_Owned _ArrayElem` 指针的分配与释放通过 `safe_malloc_array`/`safe_calloc_array` 与 `safe_free_array` 实现：

```c
#include "bishengc_safety.hbs"
// _Safe T *_Owned _ArrayElem safe_malloc_array<T>(size_t size, T initializer);
// _Safe T *_Owned _ArrayElem safe_calloc_array<T>(size_t size);
// _Safe void safe_free_array(void *_Owned _ArrayElem);

_Safe int main(void) {
  int *_Owned _ArrayElem p1 = safe_malloc_array(10, 2); // 分配带有 10 个 int 的数组，每个元素初始化为 2
  int *_Owned _ArrayElem p2 = safe_calloc_array<int>(10); // 分配带有 10 个 int 的数组，每个元素初始化为 0
  safe_free_array((void *_Owned _ArrayElem)p1);
  safe_free_array((void *_Owned _ArrayElem)p2);
}
```

当 `safe_malloc_array`/`safe_calloc_array` 的 `size` 为 0 时，该调用返回一个非空但不能解引用的指针。该指针也需要释放，否则仍视为内存泄漏。

`safe_malloc_array`/`safe_calloc_array` 与 `safe_free_array` 的实现会通过 `malloc`/`calloc` 与 `free` 进行分配、释放，因此由 `safe_malloc_array`/`safe_calloc_array` 分配得到的 `_Owned _ArrayElem` 指针可以在转为裸指针后使用 `free` 释放，由 `malloc`/`calloc` 等分配函数分配得到的裸指针也可以在转为 `_Owned _ArrayElem` 指针后使用 `safe_free_array` 进行释放。

**允许的运算**

| 操作 | `T *_Owned` | `T *_Owned _ArrayElem` |
| ---- | ----------- | ---------------------- |
| 解引用 `*p`、成员访问 `p->field` | 允许 | 允许 |
| 取下标 `p[i]` | 不允许 | 允许 |
| 指针算术运算 `+` `-` `+=` `-=` `++` `--` | 不允许 | 不允许 |
| 比较运算 `==` `!=` `>=` `<=` `>` `<` | 允许 | 允许 |

`_Owned _ArrayElem` 指针可以取下标 `[]`，但是不能进行算术运算。这样可以保证 `safe_free_array` 入参指针是未偏移的，避免出现 invalid free。需要对指针进行算术运算、自增自减时可先取借用生成 `_Borrow _ArrayElem` 指针，再对其进行运算（该规则在 `_Borrow _ArrayElem` 指针部分讨论）。

```c
int * _Owned _ArrayElem p = safe_malloc_array(10, 42); // 分配 10 个 int 元素，初始值为 42
p = p + 10; // error: _Owned _ArrayElem 不能进行算术运算
safe_free_array((void * _Owned _ArrayElem)p); // 上一行报错可避免此处 invalid free
```

**类型转换**

1. `_Owned _ArrayElem` 指针不能转换为其他安全指针类型（包括 `_Owned` 指针与任何借用指针），其他安全指针类型也不能转换为 `_Owned _ArrayElem` 指针。进行 `_Owned _ArrayElem`指针与裸指针之间的转换时不能使用C的强制类型转换语法，需要在非安全区使用以下两个内置函数进行转换：
- `__take_array_from_raw(p)`：将裸指针 `p` 转为 `_Owned _ArrayElem` 指针，并取得其所指数组的所有权。
- `__move_array_to_raw(p)`：将 `_Owned _ArrayElem` 指针转为裸指针并转移所有权。

```c
#include <stdlib.h>

int main() {
  int *raw = (int *)malloc(4 * sizeof(int));
  int *_Owned _ArrayElem arr = __take_array_from_raw(raw); // ok
  int *_Owned plain = (int *_Owned)arr; // error: 不允许从 T *_Owned _ArrayElem 转为 T *_Owned
  int *raw2 = __move_array_to_raw(arr); // ok
  int *_Owned _ArrayElem arr2 = (int *_Owned _ArrayElem)raw2; // error: 应使用 __take_array_from_raw
  free(raw2);
  return 0;
}
```

2. 允许进行 `T * _Owned _ArrayElem` 与 `void * _Owned _ArrayElem` 之间的显式类型转换: `T * _Owned _ArrayElem` 可在安全区显式转为 `void * _Owned _ArrayElem`，但 `void * _Owned _ArrayElem` 只能在非安全区显式转为 `T * _Owned _ArrayElem`。其他指向类型不一致的转换（如 `T * _Owned _ArrayElem` 转 `U * _Owned _ArrayElem`）均不允许。

##### 3.4.1.2. `_Borrow _ArrayElem` 指针

`_Borrow _ArrayElem` 指针表示指向数组元素的借用指针。除非明确说明或单独列出 `_Borrow _ArrayElem` 的情况，否则 [3.2 节](#32-借用) 中对 `_Borrow` 指针的规则同样适用于 `_Borrow _ArrayElem`。

**创建 `_Borrow _ArrayElem` 指针**

除指针类型转换外，`_Borrow _ArrayElem` 指针主要由以下两种方式创建：
1. 对数组下标表达式取借用：`&_Mut a[i]`、`&_Const a[i]`。`a` 可以是任何支持下标运算的类型，包括数组、`_Owned _ArrayElem`/`_Borrow _ArrayElem`指针，非安全区还包括裸指针。
2. 在赋值、函数传参、返回值等场景中，元素类型为 `T` 的数组可退化为 `T *_Borrow _ArrayElem`（见 [3.4.2 数组退化规则拓展](#342-数组退化规则拓展)）。

```c
void foo(int *_Borrow _ArrayElem p);
void bar() {
  int arr[10];
  foo(&_Mut arr[0]); // ok, 显式对数组下标取借用
  foo(arr); // ok, 数组退化为 _Borrow _ArrayElem 指针
}
```

当使用 `&_Mut a[i]`、`&_Const a[i]` 获取`_Borrow _ArrayElem`指针时，如果 `a` 是任意指针类型，那么：
1. 当 `i` 是常量 0 时（对于 `&_Mut a[0]`、`&_Const a[0]`），不要求 `a` 必定非空，结果 `_Borrow _ArrayElem` 指针的可空性与可空状态与 `a` 一致。
2. 对于其他所有下标 `i` （非零或者非常量），则 `a` 必须必定非空，结果 `_Borrow _ArrayElem` 指针也必定非空。

如果`a`是数组类型，则结果 `_Borrow _ArrayElem` 指针必定非空。

```c
void foo(int *_Owned _ArrayElem _Nullable p1) {
  int *_Borrow _ArrayElem _Nullable p2 = &_Mut p1[0]; // ok
  int *_Borrow _ArrayElem _Nullable p3 = &_Mut p1[1]; // error，需要 p1 必定非空
  if (p1) {
    int *_Borrow _ArrayElem p4 = &_Mut p1[1]; // ok
  }
  ...
}
```

为同时支持 `&_Mut a[i]`、`&_Const a[i]` 表达“取单个元素的借用”（需要`_Borrow`指针）和“取数组中元素的借用”（需要`_Borrow _ArrayElem`指针），对数组下标表达式取借用时固定返回`_Borrow _ArrayElem`指针，且`_Borrow _ArrayElem`指针可隐式转为`_Borrow`指针。详细的类型转换规则见下方“类型转换”部分。

```c
int a[10];
int *_Borrow _ArrayElem p1 = &_Mut a[0]; // ok
int *_Borrow p2 = &_Mut a[0]; // ok，隐式转换到 _Borrow 指针后不允许下标 [] 或指针算术运算
```

**允许的运算**

| 操作 | `T *_Borrow` | `T *_Borrow _ArrayElem` |
| ---- | ------------ | ------------------------ |
| 解引用 `*p`、成员访问 `p->field` | 允许 | 允许 |
| 取下标 `p[i]` | 不允许 | 允许 |
| 指针算术运算 `+` `-` `+=` `-=` `++` `--` | 不允许 | 允许 |
| 比较运算 `==` `!=` `>=` `<=` `>` `<` | 允许 | 允许 |

```c
int foo(int *_Borrow _ArrayElem data, int n) {
  int s = 0;
  for (int i = 0; i < n; ++i) {
    s += data[i]; // ok; 若为 int *_Borrow 则禁止取下标
  }
  return s;
}
```

其他额外规则：
1. `_Borrow _ArrayElem` 指针算术运算后的结果视为对同一数组 reborrow 的借用。

```c
int a[10];
int * _Borrow _ArrayElem p1 = &_Mut a[0];
int * _Borrow _ArrayElem p2 = p1 + 5; // 等效于 &_Mut p1[5]， p2 生命周期开始，p1 冻结
*p2 = 42;
// p2 生命周期结束，p1 解冻
p1[1] = 43; // ok
```

2. 当同一语句多次使用 `[]` 或 `*` 通过 `_Borrow _ArrayElem` 指针访问数组元素时，借用检查应将所有访问视为对原本的指针的使用，不认为产生临时的新借用。

```c
int * _Borrow _ArrayElem p = ...;
p[0] = p[1] + p[2]; // ok，借用检查应将其视为多次使用 p 本身，不报错
```

3. 同类型的 `_Borrow _ArrayElem` 指针之间支持减法运算。

```c
void foo(void) {
  int a[10] = {0};
  const int *_Borrow _ArrayElem p1 = &_Const a[0];
  const int *_Borrow _ArrayElem p2 = &_Const a[5];
  int n = p2 - p1; // ok, n = 5
}
```

4. 允许 `T *_Borrow _ArrayElem` 之间（忽略 `T` 上的 `const`, `volatile`, `restrict`）使用比较运算符 `==`、`!=`、`>`、`<`、`<=`、`>=`。

```c
int foo(void) {
  int a[5] = {1, 2, 3, 4, 5};
  int sum = 0;
  const int *_Borrow _ArrayElem p = &_Const a[0];
  const int *_Borrow _ArrayElem q = &_Const a[4];
  while (p <= q) { // ok
    sum += *p;
    p++;
  }
  return sum;
}
```

**类型转换**

1. `_Borrow _ArrayElem` 指针可以隐式转换为 `_Borrow` 指针，除此之外 `_Borrow _ArrayElem` 指针不能转换为其他安全指针类型。除非是 `void* _Borrow` 在非安全区显式转换为 `T* _Borrow _ArrayElem`，其他安全指针类型（包括指向非 `void` 类型的 `_Borrow` 指针）均不能转换为 `_Borrow _ArrayElem` 指针。
2. 可以在非安全区将 `_Borrow _ArrayElem` 指针显式转换为裸指针，或是从裸指针显式转换为 `_Borrow _ArrayElem` 指针。
3. 允许 `T* _Borrow _ArrayElem` 隐式转换为 `void *_Borrow _ArrayElem` 或 `void *_Borrow`，以及 `const T* _Borrow _ArrayElem` 隐式转换为 `const void* _Borrow _ArrayElem` 或 `const void* _Borrow`。对于这样的转换，非安全区总是允许，安全区要求 `T` 满足 `is_trivial_data`。反过来从指向 `void` 类型的借用往指向 `T` 类型的借用的转换只能在非安全区显式进行。除此之外，安全区与非安全区均不支持其他指向类型不同的 `_Borrow _ArrayElem` 指针间的类型转换。
4. 可变借用 `T* _Borrow _ArrayElem` 可被隐式 reborrow 得到不可变借用 `const T* _Borrow _ArrayElem` 或 `const void* _Borrow _ArrayElem` 以及去掉 `_ArrayElem` 后的 `const T *_Borrow` 或 `const void *_Borrow`。reborrow 得到指向 `void` 类型的不可变借用时，非安全区总是允许，安全区要求 `T` 满足 `is_trivial_data`。

#### 3.4.2. 数组退化规则拓展

为了在兼容 C 语言的数组相关规则的基础上让用户便于通过借用指针访问数组元素，毕昇C 在C的基础上拓展数组退化规则，使数组能够在特定情况下隐式退化为借用指针。

注：毕昇C 语言中以下场景涉及数组但不属于数组退化范畴，此类规则与 C 语言一致（数组形参除外，见下）：
1. 当元素类型为 `T` 的数组作为函数形参时，如果 `T` 是 `_Owned` 或 `_Borrow` 修饰的类型，或是包含 `_Owned` 或 `_Borrow` 成员的结构体时，毕昇C 会将数组形参调整为 `T* _Borrow _ArrayElem`；否则调整为裸指针 `T*`，与C一致。
    ```c
    void f1(int a[10]);         // 调整为 void f1(int *a)
    void f2(int *_Owned a[10]); // 调整为 void f2(int *_Owned * _Borrow _ArrayElem a)
    struct S {int * _Owned ptr; };
    void f3(struct S a[20]);    // 调整为 void f3(struct S * _Borrow _ArrayElem a)
    ```
2. 当数组在以下场景使用时，语义是使用数组整体，不发生退化：(1)在 `sizeof()`, `typeof()` 中作为参数, (2) 整体取地址、取借用，(3)作为字符串字面量初始化字符数组。

##### 3.4.2.1. 数组退化为借用指针

如果在赋值、函数传参和函数返回场景使用元素类型为 `T` 的数组，且数组需被转化为以下借用类型之一，则数组会自动退化为该类型：

- `T* _Borrow _ArrayElem` 与 `const T* _Borrow _ArrayElem`
- `T* _Borrow` 与 `const T* _Borrow`
- `void* _Borrow` 与 `const void* _Borrow`（安全区要求 `T` 满足 `is_trivial_data`，否则报错）
- `void* _Borrow _ArrayElem` 与 `const void* _Borrow _ArrayElem`（安全区要求 `T` 满足 `is_trivial_data`，否则报错）

数组`a`退化为借用指针时视为对数组首元素取借用(`&_Mut a[0]`或`&_Const a[0]`)，适用于借用检查已有规则。目标类型不为以上之一时，数组会退化为裸指针 `T*`，详见 [3.4.2.2 节](#3422-数组退化为裸指针) 。

```c
void f1(int *_Borrow _ArrayElem p) {}
void f2(int *_Borrow p) {}
void f3(void *_Borrow _ArrayElem p) {}
void f4(void *_Borrow p) {}

void foo(void) {
  int arr[4] = {1, 2, 3, 4};
  f1(arr); // ok: 数组退化为 T *_Borrow _ArrayElem
  f2(arr); // ok: 数组退化为 T *_Borrow
  f3(arr); // ok: 数组退化为 void *_Borrow _ArrayElem
  f4(arr); // ok: 数组退化为 void *_Borrow
  int *_Borrow _ArrayElem p1 = arr;  // ok: 数组退化为 T *_Borrow _ArrayElem
  int *_Borrow p2 = arr;             // ok: 数组退化为 T *_Borrow
  void *_Borrow _ArrayElem p3 = arr; // ok: 数组退化为 void *_Borrow _ArrayElem
  void *_Borrow p4 = arr;            // ok: 数组退化为 void *_Borrow
}

typedef struct {
  int data[4];
} S;

int *_Borrow _ArrayElem f5(S *_Borrow s) {
  return s->data; // ok: 数组退化为 T *_Borrow _ArrayElem
}

int *_Borrow f6(S *_Borrow s) {
  return s->data; // ok: 数组退化为 T *_Borrow
}

void *_Borrow _ArrayElem f7(S *_Borrow s) {
  return s->data; // ok: 数组退化为 void *_Borrow _ArrayElem
}

void *_Borrow f8(S *_Borrow s) {
  return s->data; // ok: 数组退化为 void *_Borrow
}

typedef struct {
  int * ptr;
} U;

_Safe void f9(U *_Borrow _ArrayElem p) {}
_Safe void f10(U *_Borrow p) {}
_Safe void f11(void *_Borrow _ArrayElem p) {}
_Safe void f12(void *_Borrow p) {}
_Safe void bar(void) {
  U arr[4] = {0};
  f9(arr);  // ok
  f10(arr); // ok
  f11(arr); // error: T 不满足 is_trivial_data
  f12(arr); // error: T 不满足 is_trivial_data
  U *_Borrow _ArrayElem p1 = arr;    // ok: 数组退化为 T *_Borrow _ArrayElem
  U *_Borrow p2 = arr;               // ok: 数组退化为 T *_Borrow
  void *_Borrow _ArrayElem p3 = arr; // error: T 不满足 is_trivial_data
  void *_Borrow p4 = arr;            // error: T 不满足 is_trivial_data
}

typedef struct {
  U data[4];
} U2;

_Safe U *_Borrow _ArrayElem f13(U2 *_Borrow s) {
  return s->data; // ok: 数组退化为 T *_Borrow _ArrayElem
}

_Safe U *_Borrow f14(U2 *_Borrow s) {
  return s->data; // ok: 数组退化为 T *_Borrow
}

_Safe void *_Borrow _ArrayElem f15(U2 *_Borrow s) {
  return s->data; // error: T 不满足 is_trivial_data
}

_Safe void *_Borrow f16(U2 *_Borrow s) {
  return s->data; // error: T 不满足 is_trivial_data
}
```

##### 3.4.2.2. 数组退化为裸指针

当元素类型为 `T` 的数组需要退化为指针但是不满足 [3.4.2.1 节](#3421-数组退化为借用指针) 所描述的情形，则数组会退化为裸指针 `T*`。这条规则使得毕昇C 对数组的处理与 C 语言兼容，保证合法 C 语言代码的语义在毕昇C 中是相同的。

数组在以下场景中会先退化为裸指针，再执行操作：
1. 赋值、函数传参和函数返回场景，但目标类型不为 [3.4.2.1 节](#3421-数组退化为借用指针) 中列举的类型。

    ```c
    _Safe void f1(int * p);
    _Safe void foo(void) {
      int a[10];
      f1(a); // ok
      int * p = a; // ok
    }

    typedef struct {
      int data[4];
    } S;

    _Safe int * f2(S * _Borrow p) {
      return p->data; // ok
    }
    ```

2. 算术运算，数组先退化到裸指针再进行运算，运算结果为裸指针类型。只允许对指针有良好定义的运算（`+,-`）。

    ```c
    int array[10];
    int * p = array + 1;
    int dist = (array + 1) - array; // 1
    ```

3. 比较

    ```c
    int array1[10];
    int array2[10];

    bool eq = array1 == array2;
    bool ne = array1 != array2;
    bool eq2 = array1 == &array1[0];
    ```

4. 作为三目运算(`?:`)的值，以及逗号(`,`)

    ```c
    int array[10];
    int * p1 = (...)? array : nullptr; // 作为 ?: 中真分支/假分支的值
    int * p2 = (... , array); // 作为逗号连接的一个表达式
    ```

5. 作为分支、循环语句和三目运算的条件

    ```c
    int array[10];
    int value = array? 1 : 0;
    if (array) {...}
    if (!array) {...}
    if (array && ...) {...}
    if (array || ...) {...}
    ```


#### 3.4.3. `_Owned` 类型作为数组成员

局部数组、结构体成员数组的元素可以是 `_Owned` 修饰的类型或含 `_Owned` 成员的结构体。毕昇C将数组内所有元素视为一个整体：数组内所有不同下标对应的相同 `_Owned` 成员使用统一的所有权状态进行跟踪。

为在保证安全的前提下平衡易用性和规则复杂度，对于可能引起所有权变更的操作（例如赋值与释放），毕昇C采取如下策略：
1. 如果特定 for 循环能在编译期保证对数组中每个元素做同样的所有权变更操作（以下称为“合格 for 循环”），那么允许使用该 for 循环改变数组元素的所有权。
2. 用户可以用 safe_swap 在不转移所有权的前提下读写数组元素。
3. 不满足以上条件的数组元素所有权变更操作均不允许。

数组离开作用域时若元素仍然持有所有权，则报内存泄漏。

##### 3.4.3.1. 使用合格 for 循环修改数组元素所有权

对于类型上包含数组大小的数组 `a`，以下条件全部满足的 `for` 循环为合格 `for` 循环：

1. 初始化部分为 `for (T i = 0; ...)` 或 `for (i = 0; ...)`，循环变量的类型为整数类型，循环变量从 0 开始，每次循环增量恰好为 1（如 `i++`、`++i`、`i += 1`）。
2. 条件部分为 `i < N`，其中 `N` 为数组长度（对定长数组必须是其长度，对变长数组 `N` 为边界变量且该变量在函数内不被修改、不被取地址或取借用），循环变量的类型的可表达范围必须包含`N`。
3. 循环体内不修改循环变量（不允许 `i++`、`i = ...` 等）。循环变量在整个生命周期内没有被取地址、取可变借用。
4. 循环体内没有 `break`、`return`、`goto` 等提前退出循环的语句（嵌套循环内的 `break` 不影响外层循环的判定）。可以包含 `continue` 或只跳转到循环内的 `goto` 语句。
5. 循环体内对数组只使用形如 `a[i]`（对于一维数组）、`a[i][j]`（对于多维数组，外层循环对应第一维、内层循环对应后续维度，维度顺序必须与声明一致）、`a[i].f`（对于结构体数组的字段）的表达式。

合格 `for` 循环的循环体内，数组内 `_Owned` 元素的所有权规则与单个 `_Owned` 类型的变量的所有权规则一致。循环结束后下标为 `i` 的元素的所有权状态即为数组所有元素的所有权状态。

```c
#include "bishengc_safety.hbs"

_Safe void test(void) {
  int *_Owned a[3] = {safe_malloc(1), safe_malloc(2), safe_malloc(3)};
  for (int i = 0; i < 3; i++) {
    safe_free((void *_Owned)a[i]); // ok: 合格 for 循环内允许元素转移
  }
}
```

**数组内所有权状态一致性要求**

循环结束时，不允许一部分执行路径上 `_Owned` 元素持有所有权，一部分执行路径上 `_Owned` 元素失去所有权。释放时可以使用判空 `if` 等方式跳过对空指针的释放，不会认为所有权结果不一致而导致报错（空指针也视为没有所有权）。

```c
#include "bishengc_safety.hbs"

_Safe void test1(void) {
  int *_Owned a[3] = {safe_malloc(1), safe_malloc(2), safe_malloc(3)};
  for (int i = 0; i < 3; i++) {
    if (i != 1) {
      safe_free((void *_Owned)a[i]); // error, 循环结束时 a[1] 仍保留所有权但其他元素失去所有权
    }
  }
}

_Safe void test2(void) {
  int *_Owned a[3] = {safe_malloc(1), safe_malloc(2), safe_malloc(3)};
  for (int i = 0; i < 3; i++) {
    if (a[i] != nullptr) {
      safe_free((void *_Owned)a[i]); // ok
    }
  }
}
```

**多维数组嵌套**

对多维数组 `int *_Owned a[2][3]`，正确写法是外层 `for (int i = 0; i < 2; i++)`、内层 `for (int j = 0; j < 3; j++)` 并访问 `a[i][j]`；若维度顺序颠倒（如外层 `j`、内层 `i` 访问 `a[i][j]`），则不是合格嵌套，元素转移被禁止。

```c
#include "bishengc_safety.hbs"

_Safe void test(void) {
  int * _Owned a[10][20];
  for (int i = 0; i < 10; i++) {
    for (int j = 0; j < 20; j++) {
      a[i][j] = safe_malloc(i * j); // 分配
    }
  }
  for (int i = 0; i < 10; i++) {
    for (int j = 0; j < 20; j++) {
      safe_free((void *_Owned)a[i][j]); // 释放
    }
  }
}
```

**数组类型限制**

能够使用合格 `for` 循环改变数组元素所有权的前提是数组的类型中包含数组大小。所有定长数组、VLA 都满足该条件。但是对于结构体中的柔性数组成员（flexible array member）：

```c
struct S {
  int len;
  int *_Owned arr[]; // arr 是柔性数组成员
};
```

其在数组类型中没有大小，同类型的不同对象也可以有不同的大小。对于这样的数组，编译器无法验证某个 `for` 循环是否满足“循环上界等于数组长度”的要求。因此，柔性数组成员不会有合格 `for` 循环，不能用循环改变数组元素所有权。

##### 3.4.3.2. 合格 for 循环外禁止修改数组元素所有权

在合格循环之外，不允许对数组元素执行所有权转移，包括赋值、初始化、传参、返回等操作。其他不改变所有权的操作（解引用、指针比较、取借用）在满足其他规则的前提下仍然允许。

如需在合格 for 循环外修改数组元素，可以使用 `safe_swap` 将元素替换出来，再进行操作。
```c
int * _Owned a[10] = {...};
int * _Owned tmp = ...;
safe_swap(&_Mut a[0], &_Mut tmp); // ok: 通过 safe_swap 交换两个值
```

对于 `_Owned _ArrayElem` 指针，也可以使用 `__move_array_to_raw` 将整个数组的所有权转移到裸指针后再进行操作。

##### 3.4.3.3. 结构体数组的 `_Owned` 字段

含多个 `_Owned` 字段的结构体数组，每个字段独立跟踪所有权：合格 `for` 循环内可对某个字段执行转移而其他字段状态不变。数组退出作用域时只对仍持有所有权的字段报告泄漏。

```c
struct S { int *_Owned a; int *_Owned b; };
_Safe void test_fields(void) {
  struct S s[2] = {{safe_malloc(1), safe_malloc(2)},
                   {safe_malloc(3), safe_malloc(4)}};
  for (int i = 0; i < 2; i++) {
    safe_free((void *_Owned)s[i].a);
    s[i].a = s[i].b; // b 移出，a 移入
  }
  for (int i = 0; i < 2; i++) {
    safe_free((void *_Owned)s[i].a);
  }
  // 函数结束：s.a、s.b 均无所有权，无泄漏
}
```

### 3.5. 非空指针

为了提高指针使用的安全性，BSC 引入了指针的可空性（Nullability）概念。

指针类型可以使用以下两种标记描述可空性。各类指针的默认标记和使用限制见 [3.5.2 节](#352-指针类型的-nullability)。

1. 被关键字 `_Nullable` 修饰的是可空指针。
2. 被关键字 `_Nonnull` 修饰的是非空指针。

BSC 编译器会在编译时检查指针的可空性，避免出现解引用空指针、通过空指针访问成员等不安全行为。

C 风格编程不可避免地使用空指针来描述逻辑：

1. 一个指针的指向需要在运行时才能确定，那么我们可以将指针初始化为空指针，在后续再根据运行状态来修改指向
2. 对于可空指针，在使用前需要判断该指针是否为空指针

BSC 同时支持 `nullptr` 关键字和 C 的宏 `NULL`，两者都是空指针常量，可以互换使用。
用户可以定义 Nullable 指针，并将其初始化为 `NULL` 或 `nullptr`。
需要对 Nullable 指针判空才能解引用。

我们用一个简单的例子来学习如何定义指针的 nullabiliy 并使用它：

```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

// 获取当前运行状态的函数
_Safe int get_current_status(void) {
  _Unsafe { return rand() % 2; }
}

_Safe void read_data<T>(T *_Borrow p) {}

struct Data {
  int value;
};

// 如果 init 成功，返回具体的地址，否则返回 nullptr
_Safe struct Data *_Owned _Nullable init_data(void) {
  if (get_current_status() == 1) {
    struct Data data = {10};
    struct Data *_Owned p = safe_malloc<struct Data>(data);
    return p;
  }
  return nullptr;
}

_Safe int main(void) {
  // 使用 _Nullable 修饰指针类型：
  struct Data *_Owned _Nullable p = init_data();
  // init 后 p 可能为空指针，因此需要先判空再使用：
  if (p != nullptr) {
    // 如果没有对 p 做判空，编译器会报 error!
    read_data(&_Mut * p);
    safe_free((void *_Owned)p);
  }
  return 0;
}
```

#### 3.5.1. 编译器可以检查哪些指针的可空性

可以用 `_Nullable` 和 `_Nonnull` 修饰任意指针类型（裸指针、_Owned 和 _Borrow 指针），
但只有指针满足以下条件时，编译器可以对它的可空性进行跟踪，从而保护空指针解引用。

1. 是左值（存在一个内存地址）
2. 不被 `volatile` 修饰（指针自己不是 volatile）
3. 不是通过访问数组得到的指针

不满足以上要求的指针无法通过判空操作修改指针的可空性。如果不可跟踪的指针 `p1` 为 `_Nullable` 且用户需要对其解引用，请先创建一个可跟踪的指针变量 `p2` 并用 `p1` 对其初始化，再对 `p2` 进行判空、解引用。

例子：

```c
// 函数的返回值不是左值
_Safe int *_Borrow _Nullable identity(int *_Borrow _Nullable p) { return p; }

_Safe void test(int *_Borrow _Nullable p, int *_Borrow _Nullable volatile vp) {
  int local = 0;
  int *_Borrow _Nullable q = nullptr;
  int *_Borrow _Nullable arr[2] = {nullptr, &_Mut local};

  if ((q = p) != nullptr) {
    *q = 1; // ok：q 是左值指针，编译器可跟踪其可空性
  }

  if ((0, q) != nullptr) {
    *q = 2; // ok：逗号表达式最终提取到 q，仍可跟踪
  }

  if (identity(p) != nullptr) { // 不是左值，无法更新其可空性
    *identity(p) = 3; // error
  }
  int *_Borrow _Nullable t1 = identity(p); // 应创建可跟踪的临时变量去接
  if (t1 != nullptr) {
    *t1 = 3; // ok
  }

  if (vp != nullptr) { // volatile 指针，无法更新其可空性
    *vp = 4; // error
  }
  int *_Borrow _Nullable t2 = vp; // 应创建可跟踪的临时变量去接
  if (t2 != nullptr) {
    *t2 = 4; // ok
  }

  if (arr[1] != nullptr) { // 指针表达式中有下标运算 '[]'，无法更新指针的可空性
    *arr[1] = 5; // error
  }
  int *_Borrow _Nullable t3 = arr[1];  // 应创建可跟踪的临时变量去接
  if (t3 != nullptr) {
    *t3 = 5; // ok
  }
}
```

#### 3.5.2. 指针类型的 Nullability

指针类型的可空性标记和指针的类型以及指针的修饰符有关：

1. 裸指针默认是 Nullable 的，`_Owned`、`_Borrow` 和 `_Take` 指针默认是 Nonnull 的。
2. 裸指针、`_Owned` 指针和 `_Borrow` 指针可以显式使用 `_Nonnull` 或 `_Nullable` 覆盖默认标记。
3. `_Take` 指针可以显式标记为 `_Nonnull`。但是同一层的 `_Take` 和 `_Nullable` 不能同时使用。

```C
// Nullable 指针：
int *_Nullable p1 = nullptr;
int *_Borrow _Nullable p2 = nullptr;
int *_Owned _Nullable p3 = nullptr;
int *p4 = nullptr;
int (*p5)(int) = nullptr;
// Nonnull 指针：
int *_Nonnull p5 = &a;
int *_Borrow _Nonnull p6 = &_Mut a;
int *_Owned _Nonnull p7 = safe_malloc<int>(5);
int *_Borrow p8 = &_Mut a;
int *_Owned p9 = safe_malloc<int>(5);
```

对于可空性标记为 Nonnull 的指针，它的可空性状态（Nullability）一定是 Nonnull 的。
如果在控制流语句中对其做了判空，那么在空的分支中，其被认为是空指针。

```C
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe int test(void) {
  int * _Owned a = safe_malloc<int>(1); // _Owned 指针默认为 _Nonnull
  if (a != nullptr) {
    safe_free((void * _Owned)a);
    return 1;
  }
  return 0; // ok 不会有 error: memory leak of value: 'a'
}

int main() {
  test();
  return 0;
}
```

对于可空性标记为 Nullable 的指针，它的可空性状态（Nullability）可能会发生变化：

1. 如果用非空表达式对其进行了赋值，那么在这条赋值语句之后可空性状态变为 Nonnull
2. 如果在控制流语句中对其做了判空，那么在非空的分支中可空性状态变为 Nonnull

```C
// 返回值类型为 Nullable
_Safe T *_Borrow _Nullable foo<T>(T *_Borrow p) { return p; }
// 返回值类型为 Nonnull
_Safe T *_Borrow bar<T>(T *_Borrow p) { return p; }

_Safe void test(void) {
  int *_Borrow _Nullable p1 = nullptr; // p1 初始化后 Nullability 为 Nullable
  *p1 = 10;                           // error

  int local = 10;
  p1 = &_Mut local;      // p1 被再赋值后 Nullability 变为 Nonnull
  *p1 = 20;             // ok

  p1 = foo(&_Mut local); // p1 被再赋值后 Nullability 变为 Nullable
  *p1 = 20;             // error

  p1 = bar(&_Mut local); // p1 被再赋值后 Nullability 变为 Nonnull
  *p1 = 20;             // ok

  int *_Borrow _Nullable p2 = foo(&_Mut local); // Nullable
  if (p2 != nullptr) // if 分支中 p2 的 Nullability 为 Nonnull
    *p2 = 10;        // ok
  else               // else 分支中 p2 的 Nullability 为 Nullable
    *p2 = 20;        // error
}

int main() {
  test();
  return 0;
}
```

#### 3.5.3. 什么是判空语句

在条件语句、循环语句的条件和三元表达式的条件表达式中，只有部分行为可以被视作“判断指针是否为空指针”：

1. 直接使用指针 `e`

- `if (p)`
- `while (s.p)`
- `p ? do_with(p) : do_without()`

2. 逻辑运算符 `!e` `e && f` `e || f`

- `if (!p)` `if (p && q)` `if (p || q)`
- `while (!s.p)`  `while (s.p && s.q)` `while (s.p || s.q)`

3. 显式和空指针做比较 `e == nullptr` `e != nullptr`

- 比较运算符具有对称性，因此 `nullptr == e` 和 `nullptr != e` 也支持

4. 可以出现赋值运算符 `e = ...`

- `if (p = q)` 只能判断 `p` 的可空性
- 赋值运算符可结合，但 `if (p = q = r)` 只能判断 `p` 的可空性

5. 可以作为逗号表达式的一部分，即 `(..., e)`

- `if (x, p != nullptr)` 可以判断 `p` 的可空性
- `if (p != nullptr, q != nullptr)` 只能判断  `q` 的可空性

6. 上述模式可以嵌套括号

其中 `e` 需要满足 3.5.1 中“可被跟踪”的要求。

对这些“判空语句”，编译器会在后续控制流中更新 `e` 的可空性状态：

- 在 `if (e)` / `while (e)` 的真分支（或循环体）里，`e` 视作 Nonnull
- 在 `if (!e)` 的假分支里，`e` 视作 Nonnull
- 在 `if (e != nullptr)` 的真分支里，`e` 视作 Nonnull
- 在 `if (e == nullptr)` 的假分支里，`e` 视作 Nonnull

```c

_Safe void test(int *_Borrow _Nullable p, int *_Borrow _Nullable q) {
  // 1) 直接指针条件
  if (p) {
    *p = 1; // ok: 真分支里 p 视作 nonnull
  }

  // 2) 逻辑运算符
  if (!p) {
    *p = 1; // error: 真分支里 p 视作 nullable
  }
  if (p && q) {
    *p = 1; // ok
    *q = 1; // ok
  }
  if (!p || !q) {
    // snip
  } else {
    *p = 1; // ok
    *q = 1; // ok
  }

  // 3) 与 nullptr 比较
  if (p != nullptr) {
    *p = 1; // ok
  }
  if (nullptr == p) {
    *p = 1; // error
  }

  // 4) 赋值/逗号包裹
  if ((q = p) != nullptr) {
    *q = 1; // ok
  }
  if ((0, q) != nullptr) {
    *q = 1; // ok
  }
}
```

#### 3.5.4. 指针的赋值、传参和返回

1. 不允许用可空表达式给可空性标记为 Nonnull 的指针赋值：
```C
// 返回值类型为 Nullable
_Safe T *_Borrow _Nullable foo<T>(T *_Borrow p) { return p; }
// 返回值类型为 Nonnull
_Safe T *_Borrow bar<T>(T *_Borrow p) { return p; }

_Safe void test(void) {
  int *_Borrow p1 = nullptr; // error: 安全区内禁止用 nullable 值给 nonnull 指针赋值

  int local = 10;
  int *_Borrow p2 = foo(&_Mut local); // error: 安全区内禁止用 nullable 值给 nonnull 指针赋值
  int *_Borrow p3 = bar(&_Mut local); // ok

  int *_Borrow _Nullable p4 = foo(&_Mut local);
  int *_Borrow p5 = p4; // error: 安全区内禁止用 nullable 值给 nonnull 指针赋值
}

int main() {
  test();
  return 0;
}
```

2. 函数调用时，如果形参类型具有 Nonnull 可空性标记，那么不能传递可空表达式作为实参：
```C
// 返回值类型为 Nullable
_Safe T *_Borrow _Nullable foo<T>(T *_Borrow p) { return p; }

// 接收 Nonnull 类型的指针作为参数
_Safe void bar(int *_Borrow p) {}

_Safe void test(void) {
  int local = 10;
  int *_Borrow _Nullable p = foo(&_Mut local);
  bar(p); // error: 要求 nonnull 指针，但实参是 nullable
}

int main() {
  test();
  return 0;
}
```

3. 函数返回值类型如果具有 Nonnull 可空性标记，不能返回可空表达式的结果：
```C
_Safe int *_Borrow return_nonnull(int *_Borrow p) {
  int *_Borrow _Nullable q = nullptr;
  return q; // error: 要求返回指针是 nonnull
}
int main() {
  int i = 1;
  int *_Borrow pi = return_nonnull(&_Mut i);
  return 0;
}
```

#### 3.5.5. 指针的强制类型转换

在开启编译选项`-nullability-check=all`后，在非安全区中不允许将 Nullable 指针强制类型转换为 Nonnull 类型：
```C
void foo() {
  int *p1 = nullptr;
  int *p2 = (int *_Nonnull)p1; // error: cannot cast possibly-null status pointer 'p1' to a '_Nonnull' pointer
  int *_Owned p3 = (int *_Owned)p1; // error: cannot cast possibly-null status pointer 'p1' to a '_Nonnull' pointer
  int *_Borrow p4 = (int *_Borrow)p1; // error: cannot cast possibly-null status pointer 'p1' to a '_Nonnull' pointer
}

int main() {
  foo();
}
```

对 Nullable 指针进行判空，那么在非空的分支中，可以强制类型转换为 Nonnull 类型：
```C
void foo() {
  int *p1 = nullptr;
  if (p1 != nullptr) {
    int *p2 = (int *_Nonnull)p1;
    int *_Owned p3 = (int *_Owned)p1;
    int *_Borrow p4 = (int *_Borrow)p1;
    safe_free((void *_Owned)p3);
  }
}

int main() {
  foo();
}
```

#### 3.5.6. 指针的解引用、成员访问

可空性标记为 Nullable 的指针的可空性状态（Nullability）会随赋值和控制流发生变化，
BSC 编译器会跟踪这些变换，保证指针解引用、成员访问等操作的安全性。
```C
// 返回值类型为 Nullable
_Safe T *_Borrow _Nullable foo<T>(T *_Borrow p) { return p; }

struct Data {
  int value;
};

_Safe void test(void) {
  struct Data data = {.value = 10};
  struct Data *_Borrow _Nullable p = foo(&_Mut data);
  p->value = 10; // error: cannot access the member through possibly-null status pointer 'p'
  if (p != nullptr) {
    // 经过判空后， nullable 会转换为 nonnull
    p->value = 10;
  }
}

int main() {
  test();
  return 0;
}
```

#### 3.5.7. 结构体成员是 Nullable 指针

初始化有 Nullable 指针成员的结构体变量时：
1. 如果是通过初始化列表进行初始化，BSC 编译器会根据初始化表达式来初始化 Nullable 指针成员的 Nullability
2. 对于其它初始化方式，直接认为 Nullable 指针成员的 Nullability 为 Nullable 的，这可能会导致本身没有问题的代码无法通过编译，此时需要对 Nullable 指针成员作再赋值，或使用判空语句，即可改变 Nullability。
```C
// 返回值类型为 Nonnull
_Safe T *_Borrow bar<T>(T *_Borrow p) { return p; }

struct Data {
  int *_Borrow _Nullable value;
};

_Safe struct Data init_data(int *_Borrow p) {
  struct Data d = {.value = p};
  return d;
}

_Safe void test(void) {
  int local = 10;
  // 使用初始化列表做初始化： 推断为 nonnull
  struct Data data1 = {.value = bar(&_Mut local)};
  *data1.value = 10;

  // 使用函数返回值做初始化： 无法推断 nullability 默认为 nullable
  struct Data data2 = init_data(&_Mut local);
  *data2.value = 10; // error: 直接使用 nullable 指针

  // 使用变量赋值做初始化： 无法推断 nullability 默认为 nullable
  struct Data data3 = data1;
  *data3.value = 10; // error: 直接使用 nullable 指针

  // 对 Nullable 指针成员作再赋值，可以改变 Nullability：
  data2.value = bar(&_Mut local);
  *data2.value = 10;

  // 通过指针判空语句，也可以改变 Nullability：
  if (data3.value != nullptr)
    *data2.value = 10;
}

int main() {
  test();
  return 0;
}
```

#### 3.5.8. `__assume_null`

`__assume_null(p)` 是一个内建函数，用于在某个程序点假定一个 `_Nullable` 指针必定为空。它是一个纯分析器提示——编译器不做契约验证，也不生成任何代码，由用户保证断言成立。

`__assume_null` 只能在 `_Unsafe` 区域中使用，因为它绕过了编译器的非空指针检查。

```c
_Safe void foo(int *_Owned _Nullable p) {
  __assume_null(p); // error: __assume_null is forbidden in the safe zone
}
```

语义规则：

1. `__assume_null` 的参数必须是一个可跟踪表达式：变量、结构体字段访问、解引用，并可以链式组合，可外加括号/隐式转换。

```c
_Safe void foo(int c, int *_Nullable p, int *_Nullable q) {
  // 逗号、三元、显式类型转换都不是可跟踪表达式：
  _Unsafe { __assume_null((p, q)); }            // error
  _Unsafe { __assume_null(c ? p : q); }         // error
  _Unsafe { __assume_null((int *_Nullable)p); } // error
  int *_Nullable arr[2];
  _Unsafe { __assume_null(arr[0]); }            // error
}
```

2. `__assume_null` 的参数类型必须是 `_Nullable` 指针或结构体。其他类型不能作为 `__assume_null` 的参数类型。

```c
_Safe void foo(void) {
  int x = 0;
  _Unsafe { __assume_null(x); } // error
}
```

3. 对于一个 `_Nullable` 指针类型的可跟踪表达式 `e`，`__assume_null` 假定其必定为空后，后续使用 `e` 前都必须先进行判空操作。

```c
void foo(int *_Nullable *_Borrow ptr) {
  *ptr = nullptr;
}
void bar(int x) {
  int *p = &x;  // 调用前，p 状态为 _Nonnull
  foo(&_Mut p); // 调用后，p 状态为 _Nullable
  _Unsafe { __assume_null(p); }
  *p = 2;       // error: 空指针解引用
}
```

4. 对于一个 `_Owned _Nullable` 指针类型的可跟踪表达式 `e`，`__assume_null` 假定其必定为空后，`e` 不再拥有所有权。

```c
_Safe void MemFree(void *_Owned _Nullable *_Borrow ptr);
_Safe void foo(void *_Owned _Nullable p) {
  MemFree(&_Mut p);
  _Unsafe { __assume_null(p); }
  // p 不拥有所有权，不报泄漏
}
```

5. 对于一个结构体类型的可跟踪表达式 `e`，`__assume_null` 假定该结构体（直接或递归地）包含的所有 `_Nullable` 字段必定为空。

```c
struct S {
  int *_Nullable p1;
  int *_Owned _Nullable p2;
};
_Safe void foo(struct S s) {
  _Unsafe { __assume_null(s); }
  // s.p1/s.p2 被假定为空，s.p2 无泄漏
}
```

6. 对于类型为 `_Owned _Nullable` 指针或（直接或递归地）包含 `_Owned _Nullable` 字段的结构体的可跟踪表达式 `e`，如果 `e` 中包含 `_Borrow` 指针解引用，则不能通过 `__assume_null` 假定其必定为空，不拥有所有权。

```c
void foo(int *_Owned _Nullable p) {
  int *_Owned _Nullable *_Borrow q = &_Mut p;
  _Unsafe { __assume_null(*q); } // error: cannot take ownership of a borrowed value
}
```

7. 结构体类型不能（直接或递归地）包含任何 `_Nonnull` 字段。因为断言一个 `_Nonnull` 字段为 `null` 与其类型矛盾。若结构体中既有 `_Nullable` 字段又有 `_Nonnull` 字段，需对 `_Nullable` 字段逐个调用 `__assume_null`。

```c
struct HasNonnull {
  int *_Nonnull q;       // _Nonnull 字段
  int *_Owned _Nullable p;
};

_Safe void baz(struct HasNonnull *_Owned s) {
  _Unsafe { __assume_null(*s); } // error
  // 改为逐字段假设：
  _Unsafe { __assume_null(s->p); } // ok
}
```

8. 若结构体的数组字段（直接或递归地）包含 `_Nullable` 指针，`__assume_null` 对该数组字段无效。

```c
struct HasArr {
  int *_Owned _Nullable ya[2];  // 含 _Nullable 指针的数组
};

_Safe void qux(struct HasArr s) {
  _Unsafe { __assume_null(s); } // warning: __assume_null has no effect on array field 'ya'
}
```

#### 3.5.9. 非空指针检查的范围和控制选项

非空指针检查是一项强大的功能，能帮助开发者在编译期识别出潜在的危险行为。同时，这会带来一定的编译性能开销和编码行为限制。**默认情况下，对非空指针的检查仅在安全区生效**，安全区的定义详见[内存安全-安全区](#安全区)章节。

在非安全区，我们将是否开启非空指针检查的选择权交给开发者，即通过编译选项`-nullability-check=value`来控制该项检查的作用域。其中`value`是一个枚举值，有2种选项`safeonly`, `all`：

1. `value`的默认值为`safeonly`，控制着检查只在安全区生效；无该编译选项时，等同`-nullability-check=safeonly`。
2. `value`值为`all`时，将整体使能非空指针检查，安全区与非安全区均开启检查。

提供一个示例说明：

```C
_Safe void test(void) {
  int *_Borrow _Nullable p = nullptr;
  _Unsafe {
    *p = 10; // error1: cannot dereference possibly-null status pointer 'p'
  }
  *p = 5; // error2: cannot dereference possibly-null status pointer 'p'
}

int main() {
  test();
  return 0;
}
```
对于上面这个示例，当编译选项`-nullability-check`不存在或者`-nullability-check=safeonly`时，只有在`_Safe`区的`error2`会被报告；当`-nullability-check=all`时，非安全区的`error1`和安全区`error2`均会被报告。

#### 3.5.10. 非空指针检查的局限

当前非空指针检查不处理指针存在别名的情况。对于安全指针间由取借用或 reborrow 带来的别名则有相应的处理规则保证安全。这在安全区可以保证不存在空指针解引用，但是在非安全区、涉及裸指针间（或裸指针与安全指针之间）存在别名的情况，非空指针检查无法保证不存在空指针解引用。若想在非安全区追求避免空指针解引用，请尽可能避免引入指针别名，以免漏检。

```c
void f(int ** p) {
  int ** p2 = p; // p2 与 p 别名
  if (p && *p && p2) {
    *p2 = nullptr; // 通过 p2 修改 *p
    **p = 10; // 空指针解引用，但是检查不报错
  }
}
int main(void) {
  int v = 0;
  int * ptr = &v;
  f(&ptr);
  return 0;
}
```

### 3.6. _Owned struct 类型 ⚠️

> ⚠️ 警告
>
> _Owned struct 目前是一个低优先级特性，可能存在错误和未定义的行为，请谨慎使用。

`_Owned struct` 是一种自定义类型，与 `struct` 不同，主要体现在非拷贝语义上，一律是 `move` 语义整体跟踪。这意味着原变量中的资源所有权会转移到新变量或参数中。本节依次介绍如何定义 `_Owned struct` 类型，如何创建 `_Owned struct` 实例。

#### 3.6.1. 定义 `_Owned struct` 类型
`_Owned struct` 类型的定义由关键字 `_Owned struct` 和自定义的名字组成，紧跟着是定义在一对花括号中 `_Owned struct` 定义体，在定义体中可以定义成员变量、析构函数、成员函数和访问修饰符。允许定义泛型 `_Owned struct`。

**限制：** `_Owned struct` 必须在翻译单元的声明层级定义（与 `_Trait` 定义、普通函数定义等同级），不允许在函数体或块作用域内定义（例如在任何函数、`main`、条件/循环等块内直接写 `_Owned struct S { ... };`）。这与标准 C 允许在函数内定义 `struct` 不同。违反时编译器报错：`_Owned struct cannot be defined in function scope; move the definition to file scope`。若在函数里需要该类型，应将 `_Owned struct` 定义放在函数外部，再在函数内使用。

示例：
```c
#include <stdio.h>

_Owned struct Person {
_Public:
  char name[50];
  int age;
  char *getName(Person *this) { return this->name; }
  int getAge(Person *this) { return this->age; }
  ~Person(Person this) {
    printf("Name = %s\n", this.getName());
    printf("Age = %d\n", this.getAge());
  }
};

int main() {
  Person p = {.name = "Tom", .age = 18};
  _Owned struct S { }; // error: _Owned struct cannot be defined in function scope; move the definition to file scope
  return 0;
}
```
上例定义了名为 `Person` 的 `_Owned struct` 类型，它有两个成员变量 `name` 和 `age`、成员函数`getName` 和 `getAge`、以及析构函数 `~Person`。

注：`_Owned struct` 与 `C struct`类似，允许结构体嵌套。

##### 3.6.1.1. 成员变量

`_Owned struct` 的成员变量分为实例成员变量和静态成员变量(由`static` 修饰)，和 `struct` 一样，成员变量定义的时候不允许写初始化。

```c
#include <stdio.h>

_Owned struct Person{
_Public:
    char name[50];
    static int age;
};

int main() {
  Person::age = 18;
  printf("%d\n", Person::age);
  return 0;
}
```

##### 3.6.1.2. 析构函数

在一个对象生命周期结束时，会自动调用析构函数。析构函数与 `_Owned struct` 类型同名，前面带有 `~`, 但是不允许写泛型参数。当用户未定义析构函数时，编译器会自动提供默认的析构函数。
```c
#include <stdio.h>

_Owned struct S {
  ~S(S this) { printf("S destructor\n"); }
};

int main() {
  S s = {};
  return 0;
}
```
当`_Owned struct`内有owned 修饰的指针的时候，该指针需要在析构函数内手动释放
```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放
#include <stdio.h>

_Owned struct Person {
_Public:
  int *_Owned age;
  ~Person(Person this) {
    printf("%d\n", *this.age);
    safe_free((void *_Owned)this.age);
  }
};

int main() {
  Person p = {.age = safe_malloc(18)};
  return 0;
}
```


析构函数的使用有以下限制：

+ 一个 `_Owned struct` 最多只能有一个析构函数。
+ 不允许作为扩展定义，不允许写返回类型，参数只有一个 `_Owned struct` 类型的 `this`, 不允许用户主动调用。
+ 析构函数内部需要将 `this` 的所有 `_Owned` 成员释放，规则同 `ownership` 的检查规则。需要注意的是如果 `this` 的成员是 `_Owned struct`类型，那么成员的释放是由编译器自动添加的。
+ 局部变量的析构函数, 如果在本函数内没有被 `move` 走，析构的顺序为先定义的变量后析构。
+ 临时变量是不支持析构的，会报内存泄漏。
+ 自定义类型内部的成员带有析构函数的时候，析构函数调用顺序：
  + 先调用外层类型的析构函数，再调用成员变量的析构函数
  + 不保证各个成员的析构函数的调用顺序
+ `_Owned struct` 及其内部的成员变量，在作用域结束时，必须处于以下两种状态之一
  + `_Owned` 状态：`_Owned struct` 及其内部所有`_Owned`修饰的成员（1.`_Owned struct` 也属于`_Owned` 修饰的成员 2.递归包含）均未被移动
  + `moved` 状态：`_Owned struct` 作为一个整体已被显式移动
+ `_Owned struct` 及其内部的成员变量，在作用域结束时，如若处于如下状态，则报错。 报错信息模板为 `partially moved _Owned struct: '%0' at scope end, %1 moved`（`%0` 为`_Owned struct` 变量名，`%1` 为被移动的成员变量名）
  1. 有成员变量被转移所有权的状态： `_Owned struct`（递归包含嵌套成员）至少有一个`_Owned` 修饰的成员被移动。结构体本身未被整体移动。
+ `_Owned struct`内 `_Owned` 修饰的指针需要在析构函数内被手动释放。如未被手动释放，则报错。 报错模板信息为 `destructor for '%0' incorrect, %1 of _Owned type and needs to be handled manually`（ `%0` 为 `_Owned struct` 变量名）

##### 3.6.1.3. 成员函数

`_Owned struct` 的成员函数分为实例成员函数和静态成员函数(不允许 `static` 修饰)。实例成员函数需要显式参数 `this`, 假设当前 `_Owned struct` 类型是 `C`, `this` 的类型可以是 `C*`、`const C*`、`C* _Borrow`、`const C * _Borrow`、`C * _Owned`。静态成员函数是没有 `this`。成员函数的访问与 `struct` 扩展成员函数访问一样(详见成员函数章节)。

注：当前不支持 `_Owned struct` 内部定义泛型函数。

```c
#include <stdio.h>

_Owned struct Person {
_Public:
  char name[50];
  int age;
  char *getName(Person *this) { return this->name; }
  char *getTypeName() { return "Preson"; }
};

int main() {
  Person p = {.name = "Tom", .age = 18};
  printf("TypeName: %s\nInstance Name: %s\n", Person::getTypeName(),
         p.getName());
  return 0;
}
```

上例是 `_Owned struct` 定义体内部实例成员函数 `getName` 和静态成员函数 `getTypeName`。

`_Owned struct` 定义体内部可以只有函数声明，把函数体外置。等同于 `_Owned struct` 定义体内部的成员函数。
示例：

```c
#include <stdio.h>

_Owned struct Person {
_Public:
  char name[50];
  int age;
  char *getName(Person *this);
  char *getTypeName();
};
char *Person::getName(Person *this) { return this->name; }
char *Person::getTypeName() { return "Preson"; }

int main() {
  Person p = {.name = "Tom", .age = 18};
  printf("TypeName: %s\nInstance Name: %s\n", Person::getTypeName(),
         p.getName());
  return 0;
}
```
`_Owned struct` 与 `struct` 类似，允许扩展成员函数（详见成员函数章节）。

##### 3.6.1.4. 访问控制控制权限

`_Owned struct` 定义体内，允许成员指定可见性分为 `_Public` 和 `_Private`, 默认为 `_Private`。只有 `_Owned struct` 定义体内部的成员函数有权访问 `_Private` 和 `_Public`成员，在`_Owned struct` 外部（包括扩展成员函数）, 只能访问 `_Public` 成员。示例：

```c
_Owned struct A{
    _Private:
    int a;
    _Public:
    int b;
};
int A::f(A* this) {
    this->a; // error
    this->b; // ok
    return 0;
}
```

#### 3.6.2. 创建 `_Owned struct`实例

`_Owned struct` 允许使用 `struct initializer` 语法创建实例，也允许单独对每个成员变量初始化（如果成员变量是 `_Public`, 此时与 `struct` 一样单独跟踪每个成员的初始化状态，但是需要在安全区状态下保证在发生 `move`、传参、析构和返回等场景下该变量一定已经完整初始化, 非安全区不做保证。同时为了方便 **`_Owned struct` 类型在声明、定义时不携带 `_Owned struct` 关键字**。

### 3.7. 安全区

#### 3.7.1. 概述

c 语言有很多规则过于灵活，不方便编译器做静态检查。因此我们引入一个新语法，使得在一定范围内的毕昇 c 代码必须遵循更严格的约束，保证在这个范围内的代码肯定不会出现“内存安全”问题。

允许用`_Safe`和`_Unsafe`关键字修饰函数、语句、括号表达式。

- `_Unsafe`表示这段代码在非安全区，这部分代码遵循标准 c 的规定，同时这部分代码的安全性由用户保证。


- `_Safe`表示这段代码在安全区，这部分代码必须遵循更严格的约束，同时编译器可以保证内存安全。


- 没有 `_Safe`或`_Unsafe`关键字修饰的全局函数默认是非安全的。

```c
#include <stdlib.h>

typedef struct File {
} FileID;

// 无关键字修饰，表示按默认非安全区
FileID *_Owned create(void) {
  FileID *p = malloc(sizeof(FileID));
  return (FileID * _Owned) p;
}
FileID *_Owned foo(FileID *_Owned p) { return p; }

// 使用 _Safe 修饰函数，表示该函数为安全函数，函数内为安全区
_Safe void safely_free(FileID *_Owned p) {
  // 使用 _Unsafe 修饰代码块，表示这段代码在非安全区。这段代码是在安全区内的非安全区，也属于非安全区
  _Unsafe { free((FileID *)p); }
}

int main(void) {
  FileID *_Owned p1 = create();
  FileID *_Owned p2 = foo(p1);
  // 使用 _Safe 修饰语句，表示这段代码在安全区
  _Safe safely_free(p2);
  return 0;
}
```

#### 3.7.2. 语法与作用域规则

1. 允许使用`_Safe/_Unsafe`修饰函数声明、函数签名、函数定义、函数指针、语句、括号表达式。

```c
// 修饰函数签名
_Safe int foo(int, int);
// 修饰函数声明
_Safe int bar(int a, int b);
// 修饰函数定义
_Safe int add(int a, int b) { return a + b; }
// 修饰函数指针
_Safe int (*p)(int, int);

_Safe int main(void) {
  // 修饰代码块
  _Safe {
    int a = 1;
  }
  _Unsafe { int b = 1; }
  // 修饰语句
  _Safe int c = 1;
  _Unsafe c++;
  // 修饰括号表达式
  char d = _Unsafe((char)c);
  return 0;
}
```

2. 不能使用`_Safe/_Unsafe`修饰全局变量、函数外类型声明、`typedef`声明（允许修饰函数指针）。

```c
_Safe int g_a; // error: 不能修饰全局变量

_Safe struct b { int a; }; // error: 不能修饰函数外类型声明

_Safe typedef int mm; // error: 不能修饰 typedef

int main() { return 0; }
```

3. 安全区内允许再包含`_Unsafe`修饰的语句、函数指针、括号表达式，非安全区内也允许再包含`_Safe`修饰的语句、函数指针、括号表达式。

```c
int add(int a, int b) { return a + b; }
_Safe int max(int a, int b) { return a > b ? a : b; }
int main() {
  _Safe {
    int a = 0;
    _Unsafe a++;
    _Unsafe {
      a = add(1, 3);
      _Safe a = max(3, 5);
    }
  }
}
```

#### 3.7.3. `_Safe` 函数的声明约束

1. `_Safe`修饰的函数，参数类型和返回类型允许是裸指针类型、成员中包含裸指针的`struct`类型、数组类型以及`union`类型。

```c
_Safe int *foo(int a); // ok: 返回值为裸指针类型

_Safe int bar(int *a); // ok: 参数类型为裸指针类型

typedef struct F {
  int *a;
} SF;

_Safe SF wrapped_foo(int a); // ok: 返回值为成员中包含裸指针类型的 struct 类型

_Safe int wrapped_bar(SF b); // ok: 参数类型为成员中包含裸指针类型的 struct 类型
```

2. `_Safe`修饰的函数，函数参数列表不可以省略。

```c
_Safe void test(); // error

_Safe void test(void); // ok
```

3. `_Safe`修饰的函数，函数参数列表不可以包含变长参数，除非该函数使用了`__attribute__((format(...)))`属性。

```c
_Safe int foo(int a, ...); // error
__attribute__((format(printf, 1, 2))) _Safe int bar(const char *fmt, ...); // ok
```

注意：即使允许声明带format属性的变长参数函数，在函数体内仍然不能使用`va_start`、`va_arg`、`va_end`等，这些操作在安全区域内是被禁止的。

4. 如果`_Trait`中的函数被声明为`_Safe`，那么要求实现`_Trait`的类型的对应成员函数也必须是`_Safe`修饰的函数。若`_Trait`中的函数未声明为`_Safe`，也允许实现`_Trait`中的类型的成员函数为`_Safe`，但编译器会给出**warning**。

```c
_Trait G {
  _Safe int *_Owned foo(This * _Owned this);
  int *_Owned bar(This * _Owned this);
};

_Safe int *_Owned int ::foo(int *_Owned this) { return this; } // ok: _Trait 实现函数必须为 _Safe
// 非 _Safe 函数的实现可以为 _Safe
_Safe int *_Owned int ::bar(int *_Owned this) { return this; }
_Impl _Trait G for int;

int main() { return 0; }
```


5. `_Safe`修饰泛型函数时，会对泛型每个实例化版本也做`_Safe`检查。

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

_Safe T identity<T>(T a) { return a; }

void foo() {
  int a = 1;
  int b = identity<int>(a);
  int *_Owned c = (int *_Owned)safe_malloc(1);
  int *_Owned d = identity<int * _Owned>(c); // ok
  int *e = identity<void *>((void *)0); // ok
  safe_free((void *_Owned)d);
}

int main() {
  foo();
  return 0;
}
```

6. 成员函数也可以被`_Safe/_Unsafe`修饰，其规则和全局函数一样。

```c
struct MyStruct<T> {
  T res;
};
_Safe T struct MyStruct<T>::foo(T a) {
  return a;
}

int main() { return 0; }
```

#### 3.7.4. 安全区内的操作限制

##### 3.7.4.1. 内存安全基本规则

1. 安全区内被调用的函数或函数指针必须是`_Safe`的函数签名，不允许调用非安全函数或函数指针。有关同名函数重声明的调用解析，详见 [3.7.5 节](#375-函数的重声明与混合模式)。作为例外，不会破坏安全区约束的内置函数可以在安全区内调用，完整白名单见 [附录D](#附录d-安全区可调用的内置函数)。

```c
_Safe void safe_foo(void) {}
_Unsafe void unsafe_foo(void) {}
_Safe void (*safe_func_ptr)(void);
_Unsafe void (*unsafe_func_ptr)(void);
int main() {
  _Safe {
    safe_foo();
    unsafe_foo(); // error: 安全区内不允许调用非安全函数
    safe_func_ptr();
    unsafe_func_ptr(); // error: 安全区内不允许调用非安全函数指针
  }
  _Unsafe {
    safe_foo();
    unsafe_foo(); // ok
    safe_func_ptr();
    unsafe_func_ptr(); // ok
  }
}
```

2. 安全区内不允许使用取地址符`&`（允许对函数取地址），只允许`&_Const`，`&_Mut`取借用。

    安全区内不允许解引用裸指针，但可以解引用`_Owned`指针、`_Borrow`指针和非空函数指针。对裸指针取下标`p[i]`（以及等价写法`i[p]`）即`*(p + i)`，属于解引用裸指针，同样不允许。安全区中允许对数组类型取下标、解引用，解读为直接对数组进行操作、不会将其视为对退化后的裸指针解引用。

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

typedef _Safe int (*unary_f)(int);
_Safe int inc(int a) { return a + 1; }

void test(unary_f _Nonnull fn) {
  _Safe {
    int a = 10;

    int *b = &a; // error: 安全区不允许取地址符号
    int c = *b; // error: 安全区不允许解引用裸指针
    int c2 = b[0]; // error: 安全区不允许对裸指针取下标，b[0] 即 *(b + 0)

    int *_Owned d = safe_malloc(2);
    int e = *d; // ok: 允许解引用owned指针
    safe_free((void *_Owned)d);

    int *_Borrow f = &_Mut a;
    int g = *f; // ok: 允许解引用borrow指针

    int h = (*fn)(1);  // ok: 允许解引用函数指针
  }
}

_Safe int test2(unary_f f) {
  if (f != nullptr) {
    return (*f)(1);  // ok: 判空后确认为非空
  }
  return 0;
}
```

##### 3.7.4.2. 类型安全限制

1. 安全区内不允许指向类型不同的指针类型之间转换，但有以下例外：
    1. 允许指向其他类型的owned指针显式转换为指向void类型的owned指针，该转换需要符合 [3.1.4.3 owned指针强制类型转换](#3143-强制类型转换) 的规则。
    2. 允许指向其他类型的borrow指针隐式或显式转换为指向void类型的borrow指针，但原类型必须满足 is_trivial_data 的条件（不含指针和 _Owned struct），否则不允许转换。允许可变借用隐式转换为不可变借用，不能使用C风格强制类型转换。从 `T*_Borrow` 一步转为 `const void*_Borrow` 时需同时满足两种转换各自的条件。
    3. 允许裸指针`T*`隐式或显式转换为`void*`、`const T*`和`const void*`，转换为`void*`和`const void*`时原类型必须满足 is_trivial_data 的条件，显式转换与隐式转换规则一致。

    安全区内不允许指针和非指针类型之间的转换。关于数组退化到指针的完整规则，详见 [3.4.2 数组退化规则拓展](#342-数组退化规则拓展)。除数组退化规则和上述例外外，安全区内不允许`_Owned/_Borrow/raw`指针之间的转换；另外，允许 `T *_Borrow _ArrayElem` 转换为 `T *_Borrow`。

```c
void test() {
  int *pa;
  double *pb;
  _Safe {
    pb = pa; // error：不允许指向类型不同的指针类型之间转换
    pa = pb; // error：不允许指向类型不同的指针类型之间转换
    pb = (double *)pa; // error：不允许指向类型不同的指针类型之间转换
  }
  int i;
  _Safe {
    pa = i; // error：不允许指针和非指针类型之间的转换
    i = pa; // error：不允许指针和非指针类型之间的转换
  }
  int *_Owned pd = (int *_Owned)pa;
  _Safe {
    pa = pd; // error：不允许 _Owned/raw 指针之间的转换
    pd = pa; // error：不允许 _Owned/raw 指针之间的转换

    void *_Owned pe = (void *_Owned)pd; // ok: 允许显式转换为void类型的owned指针
  }
  struct S {int *ptr;};
  struct S s = {.ptr = nullptr};
  int a = 0;
  _Safe {
    int *_Borrow p1 = &_Mut a;
    void *_Borrow p2 = p1; // ok: int 满足 is_trivial_data 约束，允许 int *_Borrow 隐式转换到 void *_Borrow
    struct S *_Borrow p3 = &_Mut s;
    void *_Borrow p4 = (void *_Borrow)p3; // error: struct S 不满足 is_trivial_data，不允许 struct S *_Borrow 转换到 void *_Borrow

    void *r1 = pa;             // ok: int 满足 is_trivial_data 约束，允许 int* 隐式转换到 void*
    const int *r2 = pa;        // ok: 允许 int* 隐式转换到 const int*
    const void *r3 = pa;       // ok: int 满足 is_trivial_data 约束，允许 int* 隐式转换到 const void*
    int *r4 = (int *)r1;       // error: 不允许 void* 转换到 int*
    int *r5 = (int *)r2;       // error: 不允许 const int* 转换到 int*（不能丢弃const）
    const void *r6 = (const void *)pa; // ok: 裸指针显式转换到 const void* 允许（与隐式转换规则一致）
  }
}

int main() {
  test();
  return 0;
}
```

2. 安全区内允许定义和声明`union`类型变量，允许指向union的裸指针和安全指针，但不允许对`union`成员读写和取借用。

```c
#include "bishengc_safety.hbs" // BiShengC 语言提供的头文件，用于安全地进行内存分配及释放

union U {
  int age;
  char name[16];
};

_Safe void foo(union U *p) {       // ok: 安全区允许指向union的裸指针
  int py = p->age;                 // error: 安全区不允许对 union 成员读写
  p->age = 20;                     // error: 安全区不允许对 union 成员读写
  int *_Borrow pz = &_Mut p->age;  // error: 安全区不允许对 union 成员取借用
  union U u = {10};                // ok: 安全区允许声明和初始化 union 类型变量
  int y = u.age;                   // error: 安全区不允许对 union 成员读写
  u.age = 20;                      // error: 安全区不允许对 union 成员读写
  int *_Borrow z = &_Mut u.age;    // error: 安全区不允许对 union 成员取借用
  _Unsafe {
    int y2 = u.age;                // ok: 非安全区允许对 union 成员读写
    u.age = 30;                    // ok: 非安全区允许对 union 成员读写
    int *_Borrow z2 = &_Mut u.age; // ok: 非安全区允许对 union 成员取借用
  }
  union U *_Owned p1 = safe_malloc(u);  // ok, 允许指向union的_Owned指针
  int y3 = p1->age;                // error: 安全区不允许对 union 成员读写
  p1->age = 40;                    // error: 安全区不允许对 union 成员读写
  int *_Borrow z3 = &_Mut p1->age; // error: 安全区不允许对 union 成员取借用
  safe_free((void * _Owned)p1);
  union U *_Borrow p2 = &_Mut u;   // ok, 允许指向union的_Borrow指针
  int y4 = p2->age;                // error: 安全区不允许对 union 成员读写
  p2->age = 50;                    // error: 安全区不允许对 union 成员读写
  int *_Borrow z4 = &_Mut p2->age; // error: 安全区不允许对 union 成员取借用
}
```

##### 3.7.4.3. 数值类型转换规则

安全区内不允许**隐式执行**表达范围从大向小的类型转换（比如从`long`转换为`int`，从`int`转换为`_Bool`，从`int`转换为`enum`），不允许**隐式执行**表达精度从高向低的类型转换（比如从`double`转换为`float`）。安全区内不允许将一个算术类型转换为一个枚举类型，除非是从一个枚举类型显式转换为一个表达范围更大或相等的枚举类型。安全区内不允许从浮点类型转换到整数类型。对于编译期能确定值的常量发生类型转换，或是编译期能确定取值范围的整数类型表达式转换为其他整数类型，如果目标类型可以描述这个值，那么在安全区内该类型转换可以隐式执行，否则此类转换必须显式执行且需符合上述规则。

排除枚举类型时，安全区允许执行的数值类型转换如下图所示：（若同方向支持隐式转换则一定支持显式转换；只写需显式转换则说明不允许隐式转换。表示允许转换的边有一头连着子图时，等效于连接该子图的所有结点，比如 `_Bool` 有条边指向整数，表示允许 `_Bool` 以相同规则转换为任一整数类型。）

``` mermaid
graph TB
  bool["_Bool"]
  subgraph int["整数"]
    direction LR
    subgraph signedint["有符号整数"]
      direction TB
      signedint_s["小类型"]
      signedint_l["大类型"]
      signedint_s -- 正向隐式，反向显式 --> signedint_l
    end
    subgraph unsignedint["无符号整数"]
      direction TB
      unsignedint_s["小类型"]
      unsignedint_l["大类型"]
      unsignedint_s -- 正向隐式，反向显式 --> unsignedint_l
    end
    signedint <-- 需显式互转 --> unsignedint
  end
  bool -- 正向隐式，反向显式 --> int
  subgraph fp["浮点数"]
  direction TB
    fp_s["小类型"]
    fp_l["大类型"]
    fp_s -- 正向隐式，反向显式 --> fp_l
  end
  int -- 正向显式，反向不允许 --> fp
```

###### 内置整数类型与 _Bool

1. 当将一个算术类型转换为 `_Bool` 时，当原类型的值为零，则转换后值为 0；否则，转换后值为 1 （与C一致）。
```c
int b = 0;
_Bool c = (_Bool)b; // ok: int -> _Bool; c = 0
c = (_Bool)1;       // ok: int -> _Bool; c = 1
c = (_Bool)2;       // ok: int -> _Bool; c = 1
```

2. 将一个有符号整数类型或一个表达范围更大的无符号整数类型转换为一个**无符号**整数类型时，如果原类型的值的大小在目标类型的范围内，则转换后值的大小不变；否则，转换后值的大小为"不断对原值加或减(1+目标类型的最大值)直到结果落在目标类型的范围内的值" （与C一致）。如果目标无符号整数类型的表达范围是从 0 到 $2^N-1$ 且原类型的值为 $X$，那么转换后值的大小为 $X$ 不断加或减 $2^N$ 直到结果 $Y$ 落入 0 到 $2^N-1$ 之间，转换后的值即为 $Y$。上述表示等效于将大的整数类型截断为小的无符号整数类型，或是将小的有符号整数类型通过符号位拓展转为无符号整数类型。
```c
unsigned long a = 2;
unsigned b = (unsigned) a; // ok: unsigned long -> unsigned int
int c = -1;
unsigned d = (unsigned) c; // ok: int -> unsigned int; d = 2^32 - 1
unsigned long e = (unsigned long) c; // ok: int -> unsigned long; e = 2^64 - 1
```

3. 将一个表达范围更大的整数类型转换为表达范围更小的**有符号**整数类型（不包括枚举类型）时，如果原类型的值的大小在目标类型的范围内，则转换后值的大小不变；否则，转换后值的大小由实现定义。在当前毕昇C编译器的实现中，原值超过目标类型的表示范围时，大的整数类型会截断为小的有符号整数类型。
```c
long a = 2;
int b = (int) a; // ok: long -> int
unsigned c = 4294967295; // c = 2^32 - 1
int d = (int) c; // ok: unsigned int -> int; d = -1
```

###### 枚举类型

1. 安全区只允许从一个枚举类型显式转换为另一个枚举类型（有限定条件）；安全区内不允许其他任何类型在转换为枚举类型。使用显式转换将枚举类型 `E1` 转换为另一个枚举类型 `E2` 时，当且仅当 `E2` 中包含 `E1` 所有枚举值时允许，转换后的值不变，否则编译报错。安全区内不能隐式执行枚举到枚举转换。

2. 从枚举类型隐式转换为整数类型时，遵循与整数到整数转换相同的安全区规则（见内置整数类型规则2-3）：允许转换到该枚举的底层整数类型；对于带显式底层类型的枚举，转换到其他整数类型时，仅当目标类型与底层类型符号相同且表达范围不更小，或编译期能证明取值范围可由目标类型精确表示时，才允许隐式转换。不允许隐式执行同宽异符号的枚举到整数转换。这些转换都可以显式执行，规则与整数到整数显式转换一致。

在非安全区则与 C 一致，不对枚举类型转换做额外检查。

```c
_Safe void foo(void) {
  enum E {ZERO, ONE, TWO}; // represented by int
  enum F {SUN, MON, TUES}; // represented by int
  enum F day = SUN;
  enum E num = (enum E)day; // ok: enum F -> enum E
  num = (enum E)SUN;        // ok: enum F -> enum E
  int a = num; // ok: enum E -> int
  a = ZERO;    // ok: enum E -> int
  num = 0; // error: cannot cast int to enum E in safe zone
  enum G {G1, G2};
  enum G g1 = (enum G) num; // error: cannot cast enum E to enum G in safe zone
  g1 = (enum G) ZERO; // error: cannot cast enum E to enum G in safe zone
}
_Safe void bar(void) {
  enum EU : unsigned int { EU_BIG = 0xFFFFFFFFu };
  enum EU e = EU_BIG;
  unsigned int u = e;     // ok: enum EU -> unsigned int (同符号，同底层类型)
  unsigned long long w = e; // ok: 同符号加宽
  long long s = e;        // ok: unsigned -> 更宽的有符号，保值
  int n = e;              // error: 同宽异符号，隐式转换会改变数值，不允许
  int m = (int)e;         // ok: 显式转换允许，与 (int)u 一致
}
// 不带显式底层类型的枚举与 C 保持兼容：不施加额外的符号检查。
_Safe void baz(void) {
  enum BU { BU_BIG = 0xFFFFFFFF }; // 无显式底层类型, 编译器选择同宽无符号底层类型
  enum BU e = BU_BIG;
  int n = e;              // ok: 非固定底层类型枚举保留 C 的宽松转换行为
}
```

###### 浮点类型

1. 在安全区使用显式转换将一个浮点类型转换为精度更低的另一个浮点类型时，如果原值能在目标类型中精确表示，则转换后的值不变。如果原值在目标类型的表示范围内但是无法精确表示，则转换后的结果是最近的向上或向下近似的值，取决于具体实现。如果原值在目标类型的表示范围外，则具体值取决于具体实现。当前毕昇C编译器的实现应符合 IEEE 754 规范。安全区内不能隐式执行这样的类型转换。在非安全区则行为与 C 一致，语义相同且支持隐式执行这样的类型转换。
```c
_Safe {
  double a = 1.0;
  float b = 0.0f;
  b = (float)a; // ok: double -> float
  b = a; // error: cannot implicitly cast double to float
  a = b; // ok
}
```
2. 在安全区使用显式转换将一个整数类型转换为浮点类型时，如果原值能在目标类型中精确表示，则转换后的值不变。如果原值在目标类型的表示范围内但无法精确表示，则转换后的结果是最近的向上或向下近似的值，取决于具体实现。当前毕昇C编译器的实现应符合 IEEE 754 规范、使用 IEEE 754 中的默认舍入规则。安全区内不能隐式执行这样的类型转换。安全区内不允许从浮点类型转换为整数类型。在非安全区则行为与 C 一致，语义相同且支持隐式执行这样的类型转换。
```c
_Safe {
  int a = -1;
  double b = a; // error: cannot implicitly cast int to double in safe zone
  b = (double) a; // ok: int -> double
  a = (int) b; // error: cannot cast double to int in safe zone
}
```

###### 其他规则

1. 比较运算符（`==`, `!=`, `>=`, `<=`, `>`, `<`）、逻辑运算符（`&&`, `||`, `!`）的运算结果为 `int` 类型的 0 或 1，这些值允许在安全区隐式转换到其他整数类型（因为任何基本整数类型都可以表示 0 和 1）。
```c
_Safe {
  int a = 0, b = 1;
  _Bool c = (a == 0) || (b == 0); // ok: int (0/1) -> _Bool
  char x = a < 3 || a >= 6; // ok: int (0/1) -> char
}
```

2. 对于编译期能确定值的常量发生类型转换，若目标类型可精确表示该值，则允许隐式转换。如果编译期能确定取值范围整数类型表达式转换为另一整数类型，如果原值的取值范围小于等于目标类型的表示范围，则也允许隐式转换。否则需显式转换并符合上述规则。
毕昇C保证二元位运算 `&` `|` `^` 可以在编译期确定取值范围。其他运算的支持由实现决定。
```c
_Safe {
  int a = 10l; // ok: long -> int
  unsigned long b = 2*2; // ok: int -> unsigned long

  // int -2147483648~2147483647
  int c = 2147483648; // error: 2147483648 out of range for int
  int d = (int)2147483648; // ok: long -> int; d = -2147483648
  int e = 2147483647; // ok

  // unsigned int 0~4294967295
  unsigned int f = 0;
  f = 4294967296; // error: 4294967296 out of range for unsigned int
  f = (unsigned int) 4294967296; // ok: long -> unsigned int; f = 0

  unsigned long g = (unsigned long)-1; // ok: int -> unsigned long; g = 2^64-1
  int h = (int) 1.2; // error: cannot cast double to int in safe zone
  float k = 1.0; // ok: double -> float
  float l = 1; // ok: int -> float
}
```
```c
_Safe {
  unsigned char flag = 0;
  flag = flag | 0x10;          // ok
  flag = (flag | 0x01) & 0xFF; // ok
  flag = flag | 0x100; // error: [0,255] | 0x100 超过了 unsigned char 的表示范围
  unsigned short flag2 = 0;
  flag2 = flag | 0x100; // ok
  flag2 = flag2 | 0x10000; // error: [0, 65535] | 0x10000 超过了 unsigned short 的表示范围
  unsigned int flag3 = 0; // 编译器不会跟踪 flag3 的精确范围，只使用保守的类型信息的值域（整个 unsigned int 的范围）
  flag2 = flag3 | 0x10; // error: flag3 | 0x10 超过了 unsigned short 的表示范围
  flag2 = (unsigned int)flag2 | 0x100; // error: flag2 转为 unsigned int 后取值范围扩大到 unsigned int 的范围，超出 unsigned short 的表示范围
}
```

3.  `if/while/do-while/for` 语句的条件对表达式类型的要求与C一致，任何算术类型和指针类型都可以作为条件。在条件中使用任何值不会视为额外发生类型转换。
```c
int a = 2;
_Safe {
  if (a) { // ok: if 条件可以接受 int，不认为先转成了 _Bool
    a += 1;
  } else {
    a -= 1;
  }
}
```

##### 3.7.4.4. 其他语法规则

1.  安全区内`switch`语句中的`case/default`只能存在于`switch`后面的第一层代码块中，且第一层代码块不允许有变量定义。

```c
_Safe void foo(int a) {
  switch (a) {
    int b = 10; // error: 第一层代码块不允许有变量定义
    case 0: {
        int c = 1;
        break;
    }
    {
        case 1 : { break; } // error: case 只能存在于 switch 后面的第一层代码块中
    }
    {
        default: { break; } // error: default 只能存在于 switch 后面的第一层代码块中
    }
  }
}

int main() {
  int a = 1;
  foo(a);
  return 0;
}
```

2. 安全区内不允许内嵌汇编语句。

```c
void test() {
  _Safe {
    int ret = 0;
    int src = 1;
    asm("move %0, %1\n\t" : "=r"(ret) : "r"(src)); // error: 安全区不允许内嵌汇编
  }
}
int main() { return 0; }
```

3. 安全区内，前缀/后缀自增（`++`）和自减（`--`）表达式的结果类型为 `void`，即仅允许使用其副作用（自增或自减1），不得使用 `++`/`--` 表达式的值。在返回类型为 `void` 的安全函数中，不得将 `++`/`--` 的结果直接作为 return 语句的返回值。

```c
safe void take_int(int x);
safe void foo(void) {
  int a = 0;
  a++; // ok: 安全区允许自增自减（仅副作用，表达式结果为 void）
  a--;
  int x = a++; // error: 自增自减的结果为 void 类型，不能使用其值初始化 int 变量
  int arr[5] = {1, 2, 3, 4, 5};
  arr[a++] = 0; // error: 自增自减的结果为 void 类型，不能使用其值做为 arr[] 下标
  take_int(a++); // error: 自增自减的结果为 void 类型，不能使用其值做为 take_int() 入参
  unsafe {take_int(a++);} // ok: 非安全区不受影响
  for (int i = 0; i < 10; i++) {} // ok: for 循环的迭代部分可以使用 ++/--
  int y = 0;
  y = (a++, a); // ok: a++ 先求值、完成自增，再对逗号右侧的 a 求值
  return a++; // error: 不得将 ++/-- 的结果直接作为返回值
  return (void)a++; // ok
}
```

4. 安全区内，使用字符串字面量初始化字符数组时，不允许字符数组的长度小于字符串字面量的长度（包含结尾的`\0`）。

```c
_Safe void foo(void) {
  char arr1[3] = "abc"; // error: 字符串长度为4(包含结尾的`\0`)，超出字符数组长度
  char arr2[4] = "abc"; // ok
}

```

#### 3.7.5. 函数的重声明与混合模式

同一函数标识符可以有多个声明,支持`_Safe`和`_Unsafe`混合声明。

##### 3.7.5.1. 函数声明、定义检查规则

1. 在一个编译单元内，允许对一个函数标识符进行重声明 (redeclaration)，且允许多个声明中一些是 `_Unsafe` 修饰的，一些是 `_Safe` 修饰的。同一函数名的多个声明没有顺序限制，可以先是 `_Unsafe` 声明，后是 `_Safe` 声明，也可以先是 `_Safe` 声明、再是 `_Unsafe` 声明。

```c
void f1(int *p, int a, int *q); // unsafe 版本在前
_Safe void f1(int *_Owned p, int a, int *_Borrow q); // ok, 允许再声明 safe 版本
```
```c
_Safe void f2(int *_Borrow p); // safe 版本在前
void f2(int *p);               // ok, 允许再声明 unsafe 版本
```

2. 如果一个函数名存在多个 `_Unsafe` 修饰的声明，则这些 `_Unsafe` 修饰的声明的类型之间必须是兼容的。如果一个函数名存在多个 `_Safe` 修饰的声明，则这些 `_Safe` 修饰的声明的类型之间必须是兼容的。（类型兼容的定义见 [3.9 节](#39-类型兼容)）

```c
void f1(int a, int *p); // void (int, int *)
_Unsafe void f1(int a, int *p); // ok, void (int, int *)
_Unsafe void f1(int a); // error: 声明的函数类型  void (int) 与 void (int, int *) 不兼容

_Safe void f2(int a, int *_Borrow p); // _Safe void (int, int * _Borrow)
_Safe void f2(int a, int *_Borrow p); // ok, 兼容
_Safe void f2(int a, int *_Owned p);  // error: int * _Owned 与 int * _Borrow 不兼容
```

3. 如果一个函数名既存在 `_Unsafe` 修饰的声明，又存在 `_Safe` 修饰的声明，则 `_Unsafe` 修饰的声明的类型与 `_Safe` 修饰的声明的类型必须满足 unsafe-safe 精化关系。unsafe-safe 精化关系的定义见 [3.7.5.4 节](#3754-unsafe-safe-精化关系)。

```c
void f1(int a, int *p); // void (int, int *)
_Safe void f1(int a, int *_Borrow p); // ok, void (int, int *) 对 _Safe void (int, int * _Borrow) 满足 unsafe-safe 精化关系
```
```c
void f2(int *_Owned p);             // _Unsafe void (int * _Owned)
_Safe void f2(int *_Borrow p);      // error: void (int * _Owned) 对 _Safe void (int * _Borrow) 不满足 unsafe-safe 精化关系
```

4. 函数定义可以是 `_Unsafe` 修饰的，也可以是 `_Safe` 修饰的。函数名是否有 `_Unsafe` 或 `_Safe` 修饰的声明不会限制函数定义是 `_Unsafe` 或 `_Safe`。

```c
void f1(int a, int *p);
_Safe void f1(int a, int *_Borrow p) {...} // ok, _Unsafe 声明 + _Safe 定义

_Safe void f2(int a, int * _Borrow p);
void f2(int a, int *p) {...} // ok, _Safe 声明 + _Unsafe 定义
```

5. 泛型函数不允许同时存在 `_Unsafe` 和 `_Safe` 修饰的声明或定义。

```c
_Safe void foo<T>(T a);
_Unsafe void foo<T>(T a); // error
```

##### 3.7.5.2. 函数调用解析规则

1. 在 safe 上下文使用函数名进行函数调用时，只能使用 `_Safe` 声明（如果有多个 `_Safe` 声明则会检查合并后的 `_Safe` 声明）。如果被调用的函数没有 `_Safe` 修饰的声明、只有 `_Unsafe` 修饰的声明，则编译报错。
2. 在 unsafe 上下文使用函数名进行函数调用时，优先匹配 `_Safe` 声明，如果实参无法匹配则尝试匹配 `_Unsafe` 声明（如果有多个 `_Safe` 或者多个 `_Unsafe` 声明的话会检查合并后的 `_Safe` 或 `_Unsafe` 声明）。如果都无法匹配成功，则编译报错。

```c
      void f1(int * p); // _Unsafe 声明
_Safe void f1(int *_Borrow p); // _Safe 声明

void f2(int *p); // 仅有 _Unsafe 声明，无 _Safe 声明

_Safe void foo(void) {
  int a = 0;
  int * _Borrow p = &_Mut a;
  f1(p); // ok, safe 上下文中，实参 int * _Borrow 匹配 _Safe 声明
  f2(&a); // error: f2 没有 _Safe 声明，不能在 safe 上下文中调用
}

void bar(void) {
  int a = 0;
  int * p1 = &a;
  int * _Borrow p2 = &_Mut a;
  f1(p1); // ok, unsafe 上下文中，实参 int * 不匹配 _Safe 声明，回退匹配 _Unsafe 声明
  f1(p2); // ok, unsafe 上下文中，优先匹配 _Safe 声明成功
}

void baz(int * _Owned p) {
  f1(p); // error: unsafe 上下文中，实参 int * _Owned 既不匹配 _Safe 声明，也不匹配 _Unsafe 声明
}
```

##### 3.7.5.3. 函数指针赋值规则

对于函数指针变量 `p` 和表达式 `e` ，如果有初始化或赋值 `p = e`，且 `e` 为函数名(如 `foo`)或是对函数名的取地址表达式(如 `&foo`),则有如下规则：
1. 如果 `p` 指向的函数类型是 `_Safe` 的，则要求被用于赋值的函数 `foo` 有 `_Safe` 的声明，且该声明的类型与 `p` 指向的函数类型兼容（定义见 [3.9 节](#39-类型兼容)），否则报错。
2. 如果 `p` 指向的函数类型是 `_Unsafe` 的，则要求被用于赋值的函数 `foo` 有 `_Unsafe` 的声明，且该声明的类型与 `p` 指向的函数类型兼容，否则报错。

如果 `e` 不是函数名(如 `foo`)或是对函数名的取地址表达式(如 `&foo`),则使用兼容性介绍中赋值场景的规则。

```c
void f1(int *p); // _Unsafe 声明
_Safe void f1(int *_Borrow p); // _Safe 声明

void test(void) {
  // _Safe 函数指针赋值
  typedef _Safe void (*SafeFP)(int *_Borrow);
  SafeFP sp1 = f1;  // ok, f1 有 _Safe 声明，且类型 void (int * _Borrow) 兼容
  SafeFP sp2 = &f1; // ok, 同上

  // _Unsafe 函数指针赋值
  typedef void (*UnsafeFP)(int *);
  UnsafeFP up1 = f1;  // ok, f1 有 _Unsafe 声明，且类型 void (int *) 兼容
  UnsafeFP up2 = &f1; // ok, 同上

  // 错误：_Safe 函数指针类型与函数的 _Safe 声明类型不兼容
  typedef _Safe void (*SafeFP2)(int *_Owned);
  SafeFP2 sp3 = f1; // error: f1 的 _Safe 声明类型 void (int * _Borrow) 与 SafeFP2 的 void (int * _Owned) 不兼容
}
```

##### 3.7.5.4. unsafe-safe 精化关系

类型 A 对类型 B 满足 unsafe-safe 精化关系意味着类型B在去除毕昇C语言层面的安全特性（包括类型限定符、attribute）后，与类型 A 兼容。

当函数同时具有 `_Unsafe` 声明和 `_Safe` 声明时，毕昇C要求 `_Unsafe` 声明的函数类型对 `_Safe` 声明的类型满足 unsafe-safe 精化关系。毕昇C会将 `_Unsafe` 声明与 `_Safe` 声明都保留、不会合并。

unsafe-safe 精化关系的设计基于以下指导思想：`_Safe` 声明的类型应当包含最准确的类型限定符、attribute 修饰。对于每种毕昇C引入的粘性限定符、attribute（定义见 [3.9.5 节](#395-粘性非粘性的限定符与-attribute)），`_Unsafe` 声明的类型可以无修饰，若有修饰则必须与 `_Safe` 声明的修饰一致。

调用匹配到 `_Safe` 声明时，编译器按 `_Safe` 声明的类型检查调用方；函数体只按定义自身的类型检查。`_Unsafe` 定义省略了 `_Safe` 声明上的修饰时，编译器不会用这些修饰检查函数体，函数体做到 `_Safe` 声明所承诺的行为由程序员保证。例如 `_Safe` 声明带 `__attribute__((ensure_init))` 而 `_Unsafe` 定义没有时，调用方在调用之后认为实参所指向的内存已初始化，而函数体是否在返回前完成初始化不做检查：

```c
_Safe void init(int *_Borrow __attribute__((ensure_init)) out);
      void init(int *out) { } // ok: 函数体按 _Unsafe 定义检查，不检查 ensure_init，由程序员保证初始化 *out

_Safe void use(void) {
  int x;
  init(&_Mut x);
  int y = x; // ok: 调用方按 _Safe 声明的 ensure_init 认为 x 已初始化
}
```

**定义：**
当两个类型兼容时，它们一定互相满足 unsafe-safe 精化关系。如果类型 A 与类型 B 不兼容，则当且仅当满足以下情况之一时，也视为类型 A 对类型 B 满足 unsafe-safe 精化关系：

1. （对于函数类型）两函数类型如果不兼容，则需要满足以下全部条件才满足 unsafe-safe 精化关系：
    1. A 是 `_Unsafe` 的， B 是 `_Safe` 的。
    2. A的返回值类型必须对B的返回值类型满足 unsafe-safe 精化关系。
    3. A与B都有非空的参数列表，且参数列表满足以下所有条件：
        1. 参数数量必须相同。
        2. 省略号(`...`,表示可变参数)的使用必须一致。
        3. A的每个参数类型在经过调整后对B的对应参数类型满足 unsafe-safe 精化关系。
2. （对于指针类型）两指针类型如果不兼容，则需要满足以下所有条件：
    1. A的非粘性限定符、attribute（定义见 [3.9.5 节](#395-粘性非粘性的限定符与-attribute)）与 B 相同。
    2. A指向的类型对B指向的类型满足 unsafe-safe 精化关系
    3. 如果 B 有以下两类限定符、attribute 中的一个或多个：
       1. 安全指针类型限定符：`_Owned`、`_Borrow`、`_Owned _ArrayElem`、`_Borrow _ArrayElem`、`_Take`。(`_ArrayElem`与相连的`_Owned`/`_Borrow` 作为整体进行判断)
       2. 初始化分析 attribute：`__attribute__((ensure_init))`, `__attribute__((ensure_init_if_ret(...)))`
       那么 A 中可以没有这些修饰，但是反之不允许。
    4. 不允许 A 是 `_Nonnull` 的但 B 是 `_Nullable` 的。

```c
// 1. _Unsafe 对 _Safe：不兼容但满足精化关系
      void f1(int *p);
_Safe void f1(int *_Borrow p); // ok

// 1.2 返回值类型满足精化
      int *        f2(void);
_Safe int *_Borrow f2(void); // ok

// 1.3 参数数量一致
      void f3(int *        p);
_Safe void f3(int *_Borrow p, int *q); // error, 参数数量不同

// 2.3 _Unsafe 可无粘性限定符，若有则须一致
      void f4(int *       p);
_Safe void f4(int *_Owned p);  // ok
      void f5(int *_Owned p);
_Safe void f5(int *_Owned p);  // ok, 一致
      void f6(int *_Owned  p);
_Safe void f6(int *_Borrow p); // error, _Owned 与 _Borrow 不一致

// _ArrayElem 与相连的 _Owned/_Borrow 作为整体判断
      void f7(struct S *                   p);
_Safe void f7(struct S *_Borrow _ArrayElem p); // ok
      void f8(struct S *_Borrow            p);
_Safe void f8(struct S *_Borrow _ArrayElem p); // error

// 如果 _Unsafe 的是 _Nonnull 的，_Safe 的不能是 _Nullable 的
      void f9(int *                   p);
_Safe void f9(int *_Borrow            p); // ok
      void f10(int *        _Nullable p);
_Safe void f10(int *_Borrow           p); // ok
      void f11(int *        _Nonnull  p);
_Safe void f11(int *_Borrow           p); // ok
      void f12(int *        _Nonnull  p);
_Safe void f12(int *_Borrow _Nullable p); // error
```

### 3.8. 初始化分析

#### 3.8.1. 概述

在 C 语言中，使用未初始化的变量是一种常见的未定义行为。编译器可能不会对此产生警告，但未初始化的值会导致不可预测的程序行为、安全漏洞或崩溃。

毕昇 C 在安全区（`_Safe`）中引入了**初始化分析**（Initialization Analysis），在编译期通过数据流分析确保每个变量在使用前都已被确定初始化。该分析支持结构体字段级别的精确追踪。

初始化分析默认在 `_Safe` 区域内生效，也可通过 `-uninit-check=all` 选项扩展到所有代码区域，或通过 `-uninit-check=none` 禁用。

#### 3.8.2. 代码示例

```c
_Safe void example(int cond) {
    int x;
    if (cond) {
        x = 42;
    }
    int y = x; // error: use of possibly uninitialized value: 'x'
}

_Safe void example_ok(int cond) {
    int x;
    if (cond) {
        x = 1;
    } else {
        x = 2;
    }
    int y = x; // ok: x 在所有路径上都已初始化
}
```

#### 3.8.3. 语法及语义规则

1. 在安全区中，所有局部变量（标量、指针、结构体等）在使用前必须被确定初始化。未初始化或仅在部分路径上初始化的变量会导致编译错误。

```c
_Safe void rule1(void) {
    int x;
    int y = x; // error: use of uninitialized value: 'x'
}

_Safe void rule1_ok(void) {
    int x = 0;
    int y = x; // ok
}
```

2. 对结构体类型，分析精确追踪每个字段的初始化状态。部分字段未初始化时，整体使用该结构体会报错。当所有字段都被初始化后，编译器会自动将整个结构体提升为已初始化状态。

```c
struct Pair { int a; int b; };

_Safe void rule2_partial(void) {
    struct Pair p;
    p.a = 1;
    // p.b 未初始化
    struct Pair q = p; // error: use of uninitialized value: 'p'
}

_Safe void rule2_full(void) {
    struct Pair p;
    p.a = 1;
    p.b = 2;
    struct Pair q = p; // ok: p 的所有字段都已初始化，自动提升为整体已初始化
}
```

没有可初始化存储的结构体被视为已初始化。这包括：没有任何字段的结构体，以及递归地只包含此类结构体字段的结构体。此类结构体作为某个结构体的成员时不会阻止该结构体的整体提升，直接读取此类成员也总是合法的。无名位域（如 `unsigned : 3;`）仍占用存储空间，含有无名位域的结构体不属于此类——直接整体读取仍会报告未初始化。

```c
struct Empty { };
struct Wrap { struct Empty inner; };      // 递归地只含空结构体字段
struct Outer { struct Empty e; struct Wrap w; int n; };

_Safe void rule2_empty_field(void) {
    struct Outer o;
    o.n = 1;
    struct Empty x = o.e;   // ok: o.e 无可初始化存储，直接读取合法
    struct Outer c = o;     // ok: e、w 均无需初始化，o 自动提升为整体已初始化
}

struct Bits { unsigned : 3; };

_Safe void rule2_bitfield(void) {
    struct Bits b;
    struct Bits c = b;      // error: use of uninitialized value: 'b'
}
```

3. 控制流分支中的初始化必须覆盖所有路径。如果变量仅在部分分支中被初始化，分析会报告"可能未初始化"。

```c
_Safe void rule3(int cond) {
    int x;
    if (cond) {
        x = 1;
    }
    // else 分支未初始化 x
    int y = x; // error: use of possibly uninitialized value: 'x'
}

_Safe void rule3_ok(int cond) {
    int x;
    if (cond) {
        x = 1;
    } else {
        x = 2;
    }
    int y = x; // ok
}
```

4. 取地址操作（`&_Mut`、`&_Const`、`&`）被视为对变量的使用。对未初始化的变量取地址会报错。例外：作为 `ensure_init`、`ensure_init_if_ret` 参数或 `__assume_initialized` 参数的取地址表达式不受此限制（详见 3.8.4、3.8.5 和 3.8.6）。

```c
_Safe void rule4(void) {
    int x;
    int *_Borrow p = &_Mut x; // error: use of uninitialized value: 'x'
}

_Safe void rule4_ok(void) {
    int x = 0;
    int *_Borrow p = &_Mut x; // ok
}
```

5. 有返回值的函数必须在所有路径上初始化返回值。

```c
_Safe int rule5(int cond) {
    if (cond) {
        return 1;
    }
    // 其他路径未 return
} // error: return value of `rule5` may not be initialized on all paths
```

6. 数组元素的逐个赋值**不会**将数组标记为已初始化。数组必须通过初始化列表或在 `_Unsafe` 区域中使用 `__assume_initialized` 来初始化（详见 3.8.6）。此规则同样适用于结构体中的数组字段——对数组元素的逐个写入不会将该字段标记为已初始化。

```c
_Safe void rule6_error(void) {
    int arr[3];
    arr[0] = 1;
    arr[1] = 2;
    arr[2] = 3;
    int x = arr[0]; // error: use of uninitialized value: 'arr'
}

_Safe void rule6_ok_init_list(void) {
    int arr[3] = {1, 2, 3};
    int x = arr[0]; // ok: 通过初始化列表初始化
}

_Safe void rule6_ok_assume(void) {
    int arr[3];
    arr[0] = 1;
    arr[1] = 2;
    arr[2] = 3;
    _Unsafe { __assume_initialized(&arr); }
    int x = arr[0]; // ok: 通过 __assume_initialized 标记
}

// 结构体中的数组字段同理
typedef struct { int a[2]; int b; } ArrStruct;

_Safe void rule6_struct_error(void) {
    ArrStruct s;
    s.a[0] = 1;
    s.a[1] = 2;
    s.b = 3;
    ArrStruct t = s; // error: use of uninitialized value: 's.a'
}

_Safe void rule6_struct_ok(void) {
    ArrStruct s = {{1, 2}, 3};
    ArrStruct t = s; // ok: 通过初始化列表初始化
}
```

7. 联合体（union）只有两种方式会被视为已初始化：

- 声明时带初始化器，任意形式（指定初始化、`{0}`、`{}`）；
- 一次赋值整体初始化某一个变体：标量变体（`u.f = 3.14f;`）、整个结构体变体（`u.s = (struct Inner){1, 2};`），或整个联合体（`u = other;`）。

覆盖之后，可以通过任意变体、任意深度读取（符合 C 语言联合体语义：写入任一变体覆盖全部字节），后续的部分写入也不会取消覆盖。

只写入变体中的某个字段不构成覆盖，被写入的那个字段本身也不可读；逐个字段写完整个变体同样不会累积成覆盖。只有路径上最外层的联合体可以被覆盖。读取未覆盖的联合体时，诊断信息报告最外层联合体的名字，而不是叶子字段。覆盖始终以整个变体为单位，`__assume_initialized` 和初始化契约的委托也遵循同一规则：断言或委托变体中的某个字段不会覆盖联合体，需要针对整个变体或整个联合体。

注：由于安全区内不允许直接访问联合体字段，以下示例使用非安全函数配合 `-uninit-check=all` 来展示联合体的初始化行为。

```c
// 编译选项: -uninit-check=all
struct Inner { int x; int y; };
union U { struct Inner s; float f; int a; };

void rule7_decl_init(void) {
    union U u = { .a = 42 };
    float f = u.f;              // ok: 声明时初始化，整个联合体已覆盖
}

void rule7_whole_variant(void) {
    union U u;
    u.f = 3.14f;                // 整体初始化标量变体 → 覆盖整个联合体
    int v = u.s.x;              // ok: 覆盖后可跨变体、任意深度读取
}

void rule7_whole_struct_variant(void) {
    union U u;
    u.s = (struct Inner){1, 2}; // 整体初始化结构体变体 → 覆盖整个联合体
    float f = u.f;              // ok
}

void rule7_partial(void) {
    union U u;
    u.s.x = 1;                  // 只写入变体中的一个字段 → 不构成覆盖
    int v = u.s.x;              // error: use of uninitialized value: 'u'
}

void rule7_no_accumulation(void) {
    union U u;
    u.s.x = 1;
    u.s.y = 2;                  // 逐字段写完变体也不会累积成覆盖
    float f = u.f;              // error: use of uninitialized value: 'u'
}
```

结构体成员中的联合体被覆盖后，与其他字段一样参与结构体的整体提升。

```c
// 编译选项: -uninit-check=all
struct W { union U uw; int v; };

void rule7_wrapped(void) {
    struct W w;
    w.uw.f = 3.14f;             // 经由结构体到达的变体整体赋值 → 覆盖 w.uw
    w.v = 1;                    // 所有字段均已初始化 → w 整体提升
    int v = w.uw.a;             // ok
}
```

> **已知限制**：覆盖以整个变体为单位，不做大小校验。因此用较小的变体覆盖联合体之后，读取较大的变体也不会报错，即使多出来的字节实际上并未被写入。例如：
>
> ```c
> union U2 { char c; long l; };
>
> void example(void) {
>     union U2 u;
>     u.c = 1;
>     long v = u.l; // 编译通过，但 u.l 的高位字节实际上未被写入
> }
> ```

8. 嵌套结构体支持任意深度的字段级追踪。当所有叶子字段都被初始化后，父字段和整个结构体会自动提升为已初始化状态。

```c
struct Inner { int x; int y; };
struct Outer { struct Inner inner; int z; };

_Safe void rule8(void) {
    struct Outer o;
    o.inner.x = 1;
    o.inner.y = 2;  // inner 的所有字段已初始化 → inner 自动提升
    o.z = 3;        // 所有字段已初始化 → o 自动提升
    struct Outer p = o; // ok
}
```

9. 全局变量和静态变量被视为隐式已初始化（由 C 语言规范保证零初始化），不需要显式初始化。

```c
static int global_count;

_Safe void rule9(void) {
    int x = global_count; // ok: 全局/静态变量隐式已初始化
}
```

10. 形参在函数入口视为已初始化，包含其所有子对象：调用方负责传入已初始化的实参，而在安全区中传参本身就是一次使用。

```c
struct Pair { int a; int b; };

_Safe int rule10(struct Pair s) {
    return s.a + s.b; // ok: 形参及其所有子对象在入口即已初始化
}
```

11. 复合赋值（`+=`、`|=` 等）以及 `++`、`--` 先读取对象再写回，因此它们是对该对象的一次使用，不能用于初始化。

```c
_Safe void rule11(void) {
    int x;
    x += 1; // error: use of uninitialized value: 'x'
}
```

#### 3.8.4. `__attribute__((ensure_init))`

`__attribute__((ensure_init))` 是一个参数属性，用于标注指针参数，建立初始化契约：

- **调用者**：调用后，被指向的变量标记为已初始化
- **被调用者**：编译器验证函数确实在所有返回路径上初始化了 `*param`

```c
void init_int(int *__attribute__((ensure_init)) out);

_Safe void caller(void) {
    int x;                    // 未初始化
    _Unsafe { init_int(&x); } // 调用后 x 被标记为已初始化
    int y = x;                // ok
}

// 编译器验证被调用者的契约
void good_init(int *__attribute__((ensure_init)) out) {
    *out = 42; // ok: 在返回前初始化了 *out
}

void bad_init(int *__attribute__((ensure_init)) out) {
} // error: __attribute__((ensure_init)) parameter 'out' not initialized at return
```

字段级别的部分初始化也受支持：

```c
struct Pair { int a; int b; };
void init_field(int *__attribute__((ensure_init)) p);

_Safe void field_level(void) {
    struct Pair p;
    _Unsafe {
        init_field(&p.a);  // 仅标记 p.a 为已初始化
        init_field(&p.b);  // 标记 p.b 为已初始化 → p 整体自动提升为已初始化
    }
    struct Pair q = p; // ok
}
```

当 `ensure_init` 指针所指向的类型没有可初始化存储（空结构体或递归地只含空结构体字段的结构体，见 3.8.3 规则 2）时，该契约被自动视为已履行：被调用端即使不写入 `*param` 也不会在返回处报错。

```c
struct Empty { };
void init_empty(struct Empty *__attribute__((ensure_init)) out) {
} // ok: *out 无可初始化存储，契约自动满足
```

被修饰的形参不能指向 `void`；在函数定义中，其指向的类型必须是完整类型（仅有声明时不作此要求）。

```c
struct Handle;
void handle_init(struct Handle *__attribute__((ensure_init)) h);   // ok：仅声明
void wrap(struct Handle *__attribute__((ensure_init)) h) {         // error：定义中 struct Handle 不完整
    handle_init(h);
}
void fill(void *__attribute__((ensure_init)) buf);                 // error：指向 void
```

```c
_Safe void init_safe(int *_Borrow __attribute__((ensure_init)) out);

_Safe void caller_safe(void) {
    int x;
    init_safe(&_Mut x);  // ok: 在安全区中使用 &_Mut
    int y = x;            // ok
}
```

`ensure_init` 参数在 `*param` 初始化完成前不允许被重新赋值或复制到其他变量（别名），存入结构体字段或数组元素同样算作别名。把指针作为实参传给不带契约的函数不在此列，但编译器同样不会跟踪被调用方通过它进行的写入，契约仍须在本函数内履行：

```c
void bad_reassign(int *__attribute__((ensure_init)) out) {
    int local;
    out = &local; // error: __attribute__((ensure_init)) parameter 'out' cannot be reassigned or aliased before '*out' is initialized
} // error: __attribute__((ensure_init)) parameter 'out' not initialized at return

void bad_alias(int *__attribute__((ensure_init)) out) {
    int *p = out; // error: __attribute__((ensure_init)) parameter 'out' cannot be reassigned or aliased before '*out' is initialized
    *out = 42;
}

struct Holder { int *p; };

void bad_alias_field(int *__attribute__((ensure_init)) out) {
    struct Holder h;
    h.p = out; // error: __attribute__((ensure_init)) parameter 'out' cannot be reassigned or aliased before '*out' is initialized
    *out = 42;
}
```

初始化完成后可以自由重新赋值或别名：

```c
void ok_reassign(int *__attribute__((ensure_init)) out) {
    *out = 42;         // 契约已履行
    int local = 10;
    out = &local;      // ok: *out 已初始化，指针可以自由使用
}

void ok_alias(int *__attribute__((ensure_init)) out) {
    *out = 42;         // 契约已履行
    int *p = out;      // ok: *out 已初始化
}
```

`ensure_init` 参数可以委托给另一个 `ensure_init` 函数，编译器会追踪委托链：

```c
void init_val(int *__attribute__((ensure_init)) out);

void init_delegated(int *__attribute__((ensure_init)) out) {
    init_val(out); // ok: 委托给另一个 ensure_init 函数
}
```

**重声明规则**：safe/safe unsafe/unsafe compatible 的重声明（`_Safe`/`_Safe`、`_Unsafe`/`_Unsafe` 或 default/`_Unsafe`）必须保持 `ensure_init` 一致——要么都有，要么都没有。safe unsafe compatible 的重声明（`_Safe` 与非安全）是独立的重载，`ensure_init` 差异是允许的。

```c
// safe/safe unsafe/unsafe compatible ：必须一致
_Safe void foo(int *__attribute__((ensure_init)) _Borrow out);
_Safe void foo(int *__attribute__((ensure_init)) _Borrow out) { // ok: 一致
    *out = 1;
}

// safe/safe unsafe/unsafe compatible ：不一致 → 错误
// _Safe void bar(int *__attribute__((ensure_init)) _Borrow out);
// _Safe void bar(int *_Borrow out) { ... } // error: incompatible declarations

// 不safe/safe unsafe/unsafe compatible ：allow differences
void init_value(int *__attribute__((ensure_init)) out);
_Safe void init_value(int *_Borrow out) { // ok: 不safe/safe unsafe/unsafe compatible
    // ...
}
```

**函数指针兼容性**：`ensure_init` 是函数类型的一部分。在 safe zone 中，不能把不具有 `ensure_init` 的函数转换为需要 `ensure_init` 的函数指针，赋值和显式强制转换都不行。在 unsafe zone 中，强制转换由用户自行负责，不受此约束：

```c
typedef _Safe void (*InitFn)(int *__attribute__((ensure_init)) _Borrow out);

_Safe void has_attr(int *__attribute__((ensure_init)) _Borrow out) { *out = 1; }
_Safe void no_attr(int *_Borrow out) { *out = 1; }

_Safe void test(void) {
    InitFn fn = has_attr; // ok: 签名匹配
    // InitFn fn2 = no_attr; // error: 目标需要 ensure_init 但源没有
    // InitFn fn3 = (InitFn)no_attr; // error: safe zone 中显式强制转换也不能绕过该约束
    _Unsafe {
        InitFn fn4 = (InitFn)no_attr; // ok: unsafe zone 中由用户自行负责，允许强制转换
    }
}
```

通过函数指针的间接调用同样支持 `ensure_init` 效果验证：

```c
_Safe void indirect_call(InitFn fn) {
    int x;
    fn(&_Mut x); // ok: ensure_init 通过函数指针类型识别
    int y = x;   // ok: x 已通过 ensure_init 标记为已初始化
}
```

#### 3.8.5. `__attribute__((ensure_init_if_ret(arg)))`

**概要**：`ensure_init_if_ret` 用于表达「函数内有条件地对入参做初始化」——把「是否初始化」与「函数返回值」绑定，从而减少不必要的声明时初始化。

**动机**：目前毕昇 C 要么在声明变量的函数内初始化，要么把变量传给带 `ensure_init` 的形参由被调用函数初始化（后者要求该形参指向的内存在**所有**返回路径上都被初始化）。但有一类在 C 中广泛存在的接口——返回成功值（如 `0`）时才回填输出参数、返回失败值时不碰它——无法用 `ensure_init` 表达：

```c
// 返回 0 时才初始化 *info；因失败路径不写，标不了 ensure_init
_Safe unsigned int Init(Info *_Borrow info);
```

现状下只能在声明处先用初始化列表做一次冗余初始化，或在调用前用 `__assume_initialized`——后者是不安全调用，会漏掉对 `Init` 内部是否真正初始化 `*info` 的检查，破坏安全性。`ensure_init_if_ret(arg)` 填补这一空缺：返回值等于 `arg` 时才要求被修饰形参指向的内存被初始化，既不破坏安全区安全性，又避免性能敏感场景下的冗余初始化：

```c
_Safe unsigned int Init(Info *_Borrow __attribute__((ensure_init_if_ret(0))) info);
_Safe unsigned int GetSize(const Info *_Borrow info);

_Safe unsigned int example(void) {
    Info info;                                 // 无需声明时初始化
    unsigned int ret = Init(&_Mut info);
    if (ret != 0) return ret;
    unsigned int size = GetSize(&_Const info); // ok：info 已初始化
    return 0;
}
```

##### 语法

`__attribute__((ensure_init_if_ret(arg)))` 接收一个参数 `arg`，表示「函数返回值为 `arg` 时，才要求被修饰的形参指向的内存被初始化」。

```c
int foo1(int *__attribute__((ensure_init_if_ret(2))));                            // ok
_Safe int foo2(int *_Borrow __attribute__((ensure_init_if_ret(0))));              // ok
_Safe int foo3(__attribute__((ensure_init_if_ret(1))) int *_Borrow, int, float);  // ok
```

##### 语义检查

**1. 只能修饰函数形参。**

```c
typedef _Safe int (*FP)(int *_Borrow __attribute__((ensure_init_if_ret(0))), int *_Borrow); // ok
_Safe int foo(int *_Borrow p, __attribute__((ensure_init_if_ret(1))) int *_Borrow q);       // ok

__attribute__((ensure_init_if_ret(1))) int g_a;        // error：不能修饰全局变量
_Safe void bar(int *_Borrow p, int *_Borrow q) {
    int *_Borrow __attribute__((ensure_init_if_ret(0))) m; // error：不能修饰局部变量
}
```

**2. 被修饰形参的类型必须是「指向 non-const、非 `void` 类型的裸指针或可变借用」；在函数定义中，其指向的类型还必须是完整类型（仅有声明时不作此要求）。**

```c
_Safe int foo(int *_Borrow __attribute__((ensure_init_if_ret(1))), int,
              int *_Borrow __attribute__((ensure_init_if_ret(1))));               // ok
typedef _Safe int (*FP)(int *_Borrow __attribute__((ensure_init_if_ret(1))),
                        int __attribute__((ensure_init_if_ret(0))), int);          // error：第二个形参不是指针/借用
int bar(int *, int, const int *_Borrow __attribute__((ensure_init_if_ret(0))));   // error：第三个形参指向 const
int qux(void *__attribute__((ensure_init_if_ret(0))));                            // error：指向 void
struct Handle;
int try_open(struct Handle *__attribute__((ensure_init_if_ret(0))) h);            // ok：仅声明
int try_open(struct Handle *__attribute__((ensure_init_if_ret(0))) h) {           // error：定义中 struct Handle 不完整
    return -1;
}
```

**3. 函数返回类型必须是整数类型或 `_Bool`。**

```c
_Safe int   test1(int *_Borrow __attribute__((ensure_init_if_ret(1))), int);   // ok
_Safe _Bool test2(int *_Borrow __attribute__((ensure_init_if_ret(1))), int);   // ok
_Safe float test3(float *_Borrow __attribute__((ensure_init_if_ret(1))), int); // error：返回类型不符合
```

**4. `arg` 必须是整数字面量（整数类型，可为负），且必须能被函数返回类型表示。** 返回类型表示不了的 `arg` 会使契约永远无法成立——任何返回值都不等于它，调用方也写不出能命中它的判断。

```c
_Safe int   test1(int *_Borrow __attribute__((ensure_init_if_ret(1))), int);    // ok
_Safe int   test2(int *_Borrow __attribute__((ensure_init_if_ret(-1))), int);   // ok
_Safe int   test4(int *_Borrow __attribute__((ensure_init_if_ret(-1.0f))), int);// error：arg 不是整数字面量
_Safe int   test5(int *_Borrow __attribute__((ensure_init_if_ret('s'))), int);  // error：arg 不是整数字面量
_Safe _Bool test6(int *_Borrow __attribute__((ensure_init_if_ret(2))), int);    // error：_Bool 只能是 0 或 1
_Safe char  test7(int *_Borrow __attribute__((ensure_init_if_ret(128))), int);  // error：超出 char 的表示范围
```

**5. 函数指针赋值兼容。** 不允许把「无 `ensure_init_if_ret`」的函数指针类型赋给「有」的；反向（强契约赋给弱契约）允许。两端都有时，对应形参的 `arg` 必须相同。

```c
typedef _Safe int (*FP1)(int *_Borrow __attribute__((ensure_init_if_ret(0))));
typedef _Safe int (*FP2)(int *_Borrow);
_Safe int foo(int *_Borrow);
_Safe int bar(int *_Borrow __attribute__((ensure_init_if_ret(0))));

FP1 g1 = foo; // error
FP1 g2 = bar; // ok
FP2 g3 = foo; // ok
FP2 g4 = bar; // ok
```

**6. 重声明一致性。** 同安全级别（`_Safe`/`_Safe`、`_Unsafe`/`_Unsafe`）的多份声明之间，`ensure_init_if_ret` 的有无及 `arg` 必须一致；若 `_Unsafe` 声明带它，则配对的 `_Safe` 声明对应形参也必须带且 `arg` 相同。

```c
int baz(int *, int, int);
_Safe int baz(int *_Borrow __attribute__((ensure_init_if_ret(0))), int, int);   // ok

_Safe int goo(int *_Borrow __attribute__((ensure_init_if_ret(0))), int);
_Safe int goo(int *_Borrow __attribute__((ensure_init_if_ret(2))), int);        // error：两份 _Safe 声明 arg 不同
```

**7. 与 `ensure_init` 互斥。**

```c
_Safe int t(int *_Borrow __attribute__((ensure_init_if_ret(1))) __attribute__((ensure_init)), int); // error
```

##### 调用端

允许对未初始化变量取地址 / 可变借用，**前提是所得表达式直接作为带 `ensure_init_if_ret` 的实参传入**。调用返回后，只有在「返回值 == `arg`」的分支上才认为该变量已初始化，其他分支仍视为未初始化。

```c
_Safe int bar(int *_Borrow __attribute__((ensure_init_if_ret(0))));

_Safe void foo(void) {
    int a;
    (void)bar(&_Mut a); // ok
    int b = a;          // error：没有对返回值做判断，a 可能未初始化
}
_Safe void baz(void) {
    int a;
    int *_Borrow p = &_Mut a; // error：借用未直接传给 bar，且 a 未初始化
    (void)bar(p);
    int b = a;                // error：a 未初始化
}
_Safe void goo(void) {
    int a;
    int res = bar(&_Mut a);
    if (res != 0) return;
    int b = a;                // ok：a 已初始化
}
```

返回值判断支持四种形式：`e == value`、`e != value`、`value == e`、`value != e`（`value` 为整数常量表达式）。判断必须写出被比较的值：真值测试（`if (res)`、`if (!res)`）不是对返回值的判断，它只能区分 0 与非 0，无法判定返回值是否等于某个非 0 的 `arg`。其中 `e` 可以是：

- 带 `ensure_init_if_ret` 入参的函数调用 `foo(...)`；
- 与该调用关联的变量 `a`——「关联」指 `a` 在判断时的值是由「直接把 `foo(...)` 的返回值赋给 `a`」得到，且从赋值到判断之间 `a` 未被取地址、取可变借用或重新赋值。赋值途中允许整数类型转换（隐式或显式），条件是目标类型的位宽不小于源类型且不是 `_Bool`，或者转换回 `foo` 的返回类型；此时 `value` 与 `arg` 都按 `a` 的类型比较。收窄转换和转换到 `_Bool` 会把多个返回值映射到同一个值上，关联随之失效。

```c
_Safe int bar(int *_Borrow __attribute__((ensure_init_if_ret(0))));
_Safe void goo(void) {
    int a;
    int res = bar(&_Mut a);
    if (res != 0) ;           // ok
    if (0 != res) ;           // ok
    if (res == 0) ;           // ok
    if (0 == res) ;           // ok
    if (bar(&_Mut a) != 0) ;  // ok（直接用调用）
    if (0 == bar(&_Mut a)) ;  // ok
    if (!res) ;               // 不是对返回值的判断：真值测试未写出被比较的值
    if (res) ;                // 同上
    if (!(res != 0)) ;        // 同上
}

_Safe int neg(int *_Borrow __attribute__((ensure_init_if_ret(-1))));
_Safe void conv(void) {
    int a;
    unsigned u = (unsigned)neg(&_Mut a);
    if (u == 4294967295u) { int b = a; }       // ok：换符号不丢值，-1 在 unsigned 中是 4294967295
    long l = (long)neg(&_Mut a);
    if (l == -1) { int b = a; }                // ok：加宽
    unsigned char c = (unsigned char)neg(&_Mut a);
    if (c == 255) { int b = a; }               // error：收窄后 255 也可能来自返回值 255，关联失效
}
```

**执行路径交汇处的关联**：在分支、条件表达式或循环语句结束后的执行路径交汇处，仅当每条执行路径上 `r` 都与同一个调用关联时，交汇后 `r` 仍与该调用关联；否则关联在交汇处失效。其余路径上 `r` 的值是否可能等于 `arg`、对象是否已被初始化，都不改变这一点。需要时把判断写在调用所在的分支内。

```c
_Safe int bar(int *_Borrow __attribute__((ensure_init_if_ret(0))));

_Safe void bad(int c) {
    int a;
    int r = c ? bar(&_Mut a) : -1;
    if (r == 0) {
        int b = a;              // error：只有一条路径上 r 与调用关联，关联在交汇处失效
    }
}
_Safe void ok(int c) {
    int a;
    if (c) {
        int r = bar(&_Mut a);
        if (r == 0) {
            int b = a;          // ok：判断与调用在同一条路径上
        }
    }
}
_Safe void loop(int n) {
    int a;
    int r = 1;
    for (int i = 0; i < n; i++)
        r = bar(&_Mut a);
    if (r == 0) {
        int b = a;              // error：循环执行 0 次的路径上 r 未与调用关联
    }
}
```

##### 被调用端

对带 `ensure_init_if_ret(arg)` 的形参 `p` 做初始化检查：初始认为 `*p` 未初始化；若在「返回值为 `arg`」的分支上 `*p` 未完成初始化则报错（结构体要求所有字段都被初始化）。

```c
typedef struct { int a; int b; } S;

_Safe unsigned int ok(int a, S *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    if (a == 2) return 1;       // ok：返回 1 的路径不要求初始化
    p->a = 1; p->b = 2;
    return 0;                   // ok：返回 0 的路径已初始化
}
_Safe unsigned int bad(int a, S *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    if (a == 2) { p->a = 0; p->b = 0; return 1; } // ok
    p->a = 1;
    return 0;                   // error：(*p).b 未初始化
}
```

**返回条件表达式**：`return` 的操作数是条件表达式时，每个分支按各自的 `return` 检查，即 `return c ? x : y;` 与 `if (c) return x; else return y;` 的检查结果相同。把条件表达式的值先存入变量再返回则不是这种情形，该变量在交汇处不再与调用关联。

```c
_Safe int inner(int *_Borrow __attribute__((ensure_init_if_ret(0))) p);

_Safe int f1(int c, int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    return c ? inner(p) : -1;   // ok：一个分支返回 inner 的结果，另一个分支返回的 -1 不等于 arg
}
_Safe int f2(int c, int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    return c ? inner(p) : 0;    // error：返回 0 的分支上 *p 未初始化
}
_Safe int f3(int c, int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    int r = c ? inner(p) : -1;
    return r;                   // error：r 不是整数常量，且在交汇处不再与调用关联
}
```

**转发带 `ensure_init_if_ret` 的调用结果**：直接返回与调用关联的值时，该路径由被调函数的契约保证——被调函数返回 `arg` 即已初始化 `*p`，前提是两者的 `arg` 相同。返回类型不同时沿用调用端的转换规则：位宽不减且不转到 `_Bool` 的整数转换保持关联，收窄转换使关联失效。

```c
_Safe int inner(int *_Borrow __attribute__((ensure_init_if_ret(0))) p);

_Safe unsigned g1(int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    return (unsigned)inner(p);  // ok：换符号不丢值
}
_Safe short g2(int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    return (short)inner(p);     // error：收窄后返回 0 的可能不止 inner 返回 0 这一种情形
}
```

**改变 `p` 的指向**是允许的，但在「返回 `arg`」的分支上，改指之前必须先初始化 `*p`。

```c
_Safe int foo(int a, int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    if (a == 1) return 1;
    *p = 2;
    int b = 3;
    p = &_Mut b;                // ok：*p 已初始化，可改变 p 的指向
    return 0;
}
```

**把 `p` 赋给其他变量**也允许，但赋值前必须先初始化 `*p`。

```c
_Safe int foo(int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    int *_Borrow q = p;         // error：*p 未初始化
    *p = 2;
    return 0;
}
_Safe int bar(int a, int *_Borrow __attribute__((ensure_init_if_ret(0))) p) {
    *p = 2;
    int *_Borrow q = p;         // ok：*p 已初始化
    if (a == 1) return 1;
    return 0;
}
```

##### 已知限制

初始化检查是流敏感的定值分析，不做循环 trip-count 推理，也不追踪路径相关性，因此对某些写法会保守报错：

- 即便循环上界是常量（`for (i = 0; i < 10; i++)`），循环体仍被视作可能执行 0 次，循环内的初始化不算数；用初始化前置或 `do-while` 规避。
- 两个由同一变量控制的 `if` 被视为相互独立，可能误报；把相关检查并入同一 `if` 规避。
- 用 `&&`、`||` 组合多个条件时，组合条件中的子比较暂不被识别为对返回值的判断。
- 把返回值复制到的局部变量若被重新赋值、取地址或取可变借用，原先的关联会被丢弃。


#### 3.8.6. `__assume_initialized`

`__assume_initialized(&x)` 是一个内建函数，用于在某个程序点将变量标记为已初始化。与 `ensure_init` 不同，它**不做契约验证**——由用户保证变量确实已初始化。

每次调用只能标记**一个**变量。如需标记多个变量，须分别调用。

使用 `__assume_initialized` 函数时，参数应使用 `&`。

`__assume_initialized` 只能在 `_Unsafe` 区域中使用，因为它绕过了编译器的初始化验证。

该内建函数是路径敏感的：仅在执行到该调用的 CFG 路径上生效。

```c
_Safe void example_builtin(void) {
    int x;
    _Unsafe { __assume_initialized(&x); } // 从此处起 x 被视为已初始化
    int y = x; // ok
}

// 路径敏感：仅在执行到的路径上生效
_Safe void path_sensitive(int cond) {
    int x;
    if (cond) {
        _Unsafe { __assume_initialized(&x); }
    }
    int y = x; // error: use of possibly uninitialized value: 'x'
}

// 对结构体使用：所有字段都被标记为已初始化
_Safe void struct_example(void) {
    struct Pair s;
    _Unsafe { __assume_initialized(&s); }
    int a = s.a; // ok
    int b = s.b; // ok
}
```

注意：数组类型由于存在隐式数组退化（decay），需要使用 `&` 而非直接传递数组名：

```c
_Safe void array_example(void) {
    int arr[3];
    _Unsafe { __assume_initialized(&arr); } // ok: 使用 &
    // __assume_initialized(arr);           // error: 需要 & 表达式
}
```

支持的参数形式（取地址表达式的 lvalue 必须是下列之一的组合）：

| 形式 | 说明 |
|------|------|
| `&x` | 局部变量；若 `x` 是 `ensure_init` 指针参数，同时将 `*x` 标记为已初始化 |
| `&x.f.g...` | 局部变量的结构体字段（任意嵌套深度，纯字段访问） |
| `&*p` | `ensure_init` 指针参数所指向的整个对象 |
| `&p->f.g...` | `ensure_init` 指针所指向结构体的字段（任意嵌套深度，纯字段访问） |

对于 `&p->f...` 形式，当所指向结构体的所有字段都被标记为已初始化后，`*p` 会被自动提升为已初始化（满足 `ensure_init` 契约）。

```c
struct Pair { int a; int b; };

void assume_through_ptr(struct Pair *__attribute__((ensure_init)) out) {
    out->a = 1;
    _Unsafe { __assume_initialized(&out->b); } // 所有字段已覆盖 → *out 已初始化
}
```

**限制：参数路径中不能包含数组下标（`[i]`）。** 初始化分析将数组视为整体单元（不追踪单个元素的状态），因此必须对整个数组断言，而不能断言某个元素。

```c
struct WithArr { int arr[3]; };
struct Outer { struct WithArr s[2]; };

_Safe void array_subscript_example(void) {
    struct WithArr w;
    _Unsafe { __assume_initialized(&w.arr); }    // ok: 断言整个数组字段
    // _Unsafe { __assume_initialized(&w.arr[0]); } // error: 参数不能包含数组下标

    struct Outer o;
    _Unsafe { __assume_initialized(&o); }        // ok: 断言整个结构体
    // _Unsafe { __assume_initialized(&o.s[0].arr); }    // error: 路径中间含下标
    // _Unsafe { __assume_initialized(&o.s[0].arr[0]); } // error: 末端含下标
}
```

#### 3.8.7. 检查模式

通过编译选项 `-uninit-check=<mode>` 控制初始化分析的范围：

| 模式 | 行为 |
|------|------|
| `none` | 禁用初始化分析 |
| `safeonly`（默认） | 仅在 `_Safe` 区域内检查普通变量；初始化契约不受区域限制 |
| `all` | 在所有代码区域内检查（包括非安全区） |

注：只要启用了初始化分析（即模式不为 `none`）, 则`ensure_init` 契约验证生效（包括非安全区）。

### 3.9. 类型兼容

由于毕昇C引入了多种类型限定符、attribute，因此需要对 C 语言中原生的类型兼容概念进行扩展。

#### 3.9.1. 概述

两个类型"兼容"（compatible）意味着这两个类型可以指向同一个函数、对象等实体，且它们可以合并为一个类型（称为这两个类型的组合类型 composite type），组合类型与原来的两类型都兼容。该概念在合并声明、赋值检查等规则中被使用。

类型兼容与 unsafe-safe 精化关系（见 [3.7.5.4 节](#3754-unsafe-safe-精化关系)）中都涉及粘性、非粘性限定符与 attribute 的概念。简单来说，非粘性的限定符、attribute 在进行值传递时可以被去除或增加，因此在部分场景不影响兼容性判定；其余限定符、attribute 则都是粘性的。详细定义见 [3.9.5 节](#395-粘性非粘性的限定符与-attribute)。

#### 3.9.2. 涉及场景

毕昇C中以下场景要求两个类型兼容：

1. 相同 `_Safe`/`_Unsafe` 的函数声明与函数定义、多个函数声明之间，要求函数类型兼容；编译器会将这些兼容的函数类型合并。不同 `_Safe`/`_Unsafe` 时的规则见 [3.7.5.4 节](#3754-unsafe-safe-精化关系)。
```c
void f(int);
void f(int a) { ... }      // ok
```

2. 同一个全局对象有多个声明时，所有声明的类型必须兼容；同一编译单元内，编译器会将多个声明的类型合并。
```c
extern int arr[];
int arr[10];      // ok
```
```c
// a.cbs
extern int x;
// b.cbs
double x; // int 与 double 不兼容，运行时会有未定义行为
```

3. 在不同编译单元中声明了相同标签（tag）的 struct/union/enum 类型时（包括 `_Owned struct`），这些类型必须兼容。相同标签的 struct/union/enum 在不同编译单元中引用的是同一个类型。这些类型在不同编译单元的定义不兼容会导致未定义行为；除非类型在某一编译单元只有前向声明 (incomplete type) ，该编译单元内不允许需要完整类型定义的操作，也不需要类型兼容来避免未定义行为。
```c
// a.cbs
struct S { int x; };
// b.cbs
struct S { int x; }; // ok
```

4. 对于简单赋值场景（只包括`=`, 不包括复合赋值如`+=`,`-=`）。（初始化、函数返回、函数调用传参时对下列情况也有相同要求）
    1. 等号左右两侧类型是 `struct` 或 `union` 时，要求两侧在去除非粘性限定符、attribute后兼容。
    2. 等号左右两侧类型是指针时，若左侧是 `T * p`, 右侧是 `U * q`, 则(1)要求 `T` 和 `U` 在去除非粘性限定符、attribute后兼容，或者 `T` 或 `U` 某一方在去除非粘性限定符、attribute后是`void`；(2)每个 `U` 有的非粘性限定符、attribute 需要在 `T` 上也有修饰。
    3. 等号左侧是函数指针、右侧是函数名`foo` 或对函数名取地址的表达式`&foo`时：见 [3.7.5.3 节](#3753-函数指针赋值规则)“函数指针赋值规则”。

```c
struct S {...};
struct S s1 = ...;
const struct S s2 = s1; // ok
```
```c
const int *p = ...;
int *q = ...;
p = q; // ok
```
```c
void foo(int*);
void (*fp)(int *) = foo; // ok
```

5. 对于表达式 `e1 ? e2 : e3`，如果 `e2` 与 `e3` 都是指针，则它们的粘性限定符、attribute必须一致，且指向的类型在去除非粘性限定符、attribute后必须兼容。
```c
int *r = ...;
const int *s = ...;
const int *t = cond ? r : s; // ok
```

6. 两指针做减法时，两指针指向的类型必须是 complete type（不能指向 `void` 或是其他 incomplete type），且去除非粘性限定符、attribute后必须兼容。
```c
int a[10];
ptrdiff_t d = &a[5] - &a[0]; // ok
```

7. 两指针类型做比较 `==`, `!=`, `<`, `<=`, `>`, `>=` 时，必须满足以下情况之一：
    1. 两指针的指向类型去除非粘性限定符、attribute后兼容
    2. 两指针中有一个指向 `void` 类型
    3. 两指针中有一个是空指针常量(`nullptr`)
```c
int *p1 = ...;
const int *p2 = ...;
void *p3 = ...;
_Bool b1 = (p1 == p2); // ok
_Bool b2 = (p1 == p3); // ok
_Bool b3 = (p1 == nullptr); // ok
```

8. 强制转换后的函数指针如果被用来进行函数调用，则函数类型必须与转换后的类型兼容，否则该行为未定义。
```c
void f(int x) {...}
void (*p1)(void) = (void (*)(void))f; // p1 指向类型与 f 不兼容，调用会有未定义行为
void (*p2)(int) = (void (*)(int))p1; // p2 指向类型与 f 兼容，可以调用
p2(42); // ok
```

#### 3.9.3. 兼容性定义

当两个类型完全相同时，它们是兼容的。组合类型即源类型。

如果两个类型不完全相同，则当且仅当满足以下情况之一时，也视为这两个类型兼容：（组合类型也按以下规则递归取得）（毕昇C新增或修改的规则以 **粗体** 标注；若某规则无特殊标注，则该规则与 C11 一致）

1. （对于函数类型）两函数类型需要满足以下全部条件才兼容：（组合类型同为函数类型）
    1. **（毕昇C新增）必须有相同的 `_Safe`/`_Unsafe` 修饰。组合类型也有相同的 `_Safe`/`_Unsafe` 修饰。**
    2. 返回值类型必须兼容。组合类型的返回值是两返回值类型的组合类型。
    3. 如果两函数类型都有非空的参数列表，则需满足以下所有条件。组合类型的参数列表按下面各个条件判断中的规则进行生成。
        1. 参数数量必须相同。组合类型的参数列表也有相同数量的参数。
        2. 省略号(`...`,表示可变参数)的使用必须一致。组合类型对省略号的使用也一致。
        3. 每个参数类型在经过调整后是兼容的。组合类型对应参数是这两个参数类型的组合类型。
    4. 如果两函数类型中至少有一个参数列表为空：
        1. 如果两函数类型都有空的参数列表，则两类型兼容。组合类型的参数列表也为空。
        2. 如果一方有非空的参数列表 `p`、另一方参数列表为空：
            1. `p` 的参数列表中不能有省略号（`...`）；
            2. `p` 的每个参数类型不能是比 `int` / `unsigned int` 窄的整数类型（包括 `char`、`signed char`、`unsigned char`、`short`、`unsigned short`、`_Bool` 等）、`float`，以及这些类型带限定符的版本。
           组合类型的参数列表与 `p` 相同。
2. （对于带限定符、**attribute**的类型）所有限定符、**attribute**相同，且去除所有限定符、**attribute**后类型兼容。组合类型即为去除限定符后两类型的组合类型加上限定符、**attribute**。**（毕昇C把类型上的 attribute 也纳入兼容性判定）**
3. （对于指针类型）两指针类型带有相同的限定符与attribute **（如果没有显式的 `_Nullable`、`_Nonnull` 修饰则先补足默认修饰再进行比较）**，且指向兼容的类型。组合类型同为指针类型，其限定符、attribute 与源类型一致，指向类型是两指针指向的类型的组合类型。**（毕昇C新增 `_Nullable`、`_Nonnull` 默认修饰补充规则）**
4. （对于数组类型）两数组类型的元素类型必须兼容。组合类型同为数组类型，其元素类型是数组元素类型的组合类型。在此基础上：
    1. 如果任意一个数组类型没有长度（即 array with unknown length），则两数组类型兼容，组合类型的数组长度为另一个数组类型的长度。如果另一个数组类型也没有长度，则组合类型没有长度。
    2. 如果两数组都有长度，则具有固定长度的数组 (fixed-length array) 只与另一具有相同固定长度的数组兼容、组合类型的数组长度为该长度；具有可变长度的数组 (variable-length array, VLA) 只与另一具有相同长度的 VLA 兼容，组合类型的数组长度也是该长度。
5. （对于 struct/union/enum）相同标签的 struct/union/enum 在整个程序范围应指代同一个类型；标签不同或无标签（匿名）的 struct/union/enum 各自为独立类型，互不兼容（即使定义完全相同）。跨编译单元时，各编译单元各自持有的定义必须两两满足以下条件才兼容：
    1. 标签必须相同。
    2. 如果两个类型在其各自的编译单元内均已完成定义（不是 incomplete type），则还需满足：
        1. 成员必须一一对应：两个类型有相同数量的成员，且每个成员在对方类型中都有唯一的对应成员，每对对应成员的名称必须相同（除了 struct 中未命名的位域成员）、类型必须兼容。struct 中所有成员的声明顺序必须相同。
        2. 如果其中一个成员声明了对齐说明符（如 `_Alignas(long long)` 或 `_Alignas(8)`），则对应的另一成员也必须声明等价的对齐说明符；
        3. 对于 struct 或 union 类型，对应的位域（bit-field）必须具有相同的宽度；
        4. 对于 enum 类型，对应的枚举成员必须具有相同的值。
    3. 如果其中一方仅声明了标签而未完成定义（incomplete type），则无需满足以上第2条中的各项条件。

```c
// 1.1 必须同为 _Safe 或同为 _Unsafe
typedef void (*UnsafeFP)(int);
typedef _Safe void (*SafeFP)(int);
void f1(UnsafeFP p);
void f1(SafeFP p);      // error, _Safe 函数类型和 _Unsafe 函数类型不兼容

// 1.2 返回值类型必须兼容
int *f2(void);
const int *f2(void);    // error, int * 与 const int * 不兼容

// 1.3 参数数量、省略号必须一致
void f3(int a);
void f3(int a, int *p); // error, 参数数量不同
void f4(int a, ...);
void f4(int a);         // error, 省略号不一致

// 1.3 参数调整后兼容（顶层非粘性限定符被去除）
void f5(const int a);
void f5(int a);         // ok, 调整后都是 int

// 1.4 空参数列表兼容规则
void f6();
void f6(int a);         // ok
void f7();
void f7(char a);        // error, char 比 int 窄

// 3. 指针指向类型必须兼容
void f8(int *p);
void f8(const int *p);  // error, int 与 const int 不兼容

// 4. 数组参数调整后兼容
void f9(int a[10]);
void f9(int a[]);       // ok, 调整后都是 int *

// 5. 不同标签不兼容
struct S { int x; };
struct T { int x; };
void f10(struct S s);
void f10(struct T s);   // error, 标签不同 → 不兼容

// _Nullable/_Nonnull
void f11(int *); // 裸指针默认 _Nullable
void f11(int * _Nullable); // ok, int * 与 int * _Nullable 兼容
void f12(int * _Borrow); // _Borrow 指针默认 _Nonnull
void f12(int * _Borrow _Nonnull); // ok, int * _Borrow 与 int * _Borrow _Nonnull 兼容
void f13(int * _Owned); // _Owned 指针默认 _Nonnull
void f13(int * _Owned _Nullable); // error, int * _Owned 与 int * _Owned _Nullable 不兼容
```

#### 3.9.4. 函数参数的类型调整

所有函数声明、定义的函数参数类型都会先经过以下调整，再作为函数类型的一部分参与兼容性判断：

1. 如果函数参数类型是数组，则调整为指针。
```c
void foo(int a[10]); // 调整前
void foo(int * a); // 调整后
```
2. 如果函数参数类型是函数，则调整为函数指针。
```c
void foo(void cb(int*)); // 调整前：函数类型 void (int*)
void foo(void (*cb)(int*)); // 调整后：函数指针类型 void (*)(int*)
```
3. 函数参数类型本身的非粘性限定符、attribute会被去除。指针指向的类型上所有的限定符、attribute都不会被去除。
```c
void foo(const volatile int a); // 调整前
void foo(int a); // 调整后
void bar(const volatile int * const volatile p); // 调整前
void bar(const volatile int * p); // 调整后
```
4. 如果函数参数是指针类型且有默认的限定符、attribute（如 `_Nullable`,`_Nonnull`），但是参数未显式修饰，则为其补充默认修饰。
5. 当类型本身不是函数类型或数组类型时，类型本身不作调整，只按照规则3、4调整限定符、attribute。

#### 3.9.5. 粘性、非粘性的限定符与 attribute

毕昇C将限定符、attribute 划分为粘性、非粘性两种，在进行值传递时不影响兼容性检查的为非粘性，否则为粘性。

**定义**：在毕昇C中：
* 粘性的类型限定符包括：`_Owned`, `_Borrow`, `_ArrayElem`, `_Nullable`, `_Nonnull`, `_Take`
* 粘性的 attribute 包括：`__attribute__((ensure_init))`, `__attribute__((ensure_init_if_ret(...)))`
* 非粘性的类型限定符包括：`const`, `volatile`, `restrict`, `_Atomic`
* 目前毕昇C还没有在语言层面定义非粘性的 attribute。

**以上定义拓展的指导原则**：在引入新的类型限定符、attribute 时，应遵循以下指导原则决定新的限定符、attribute 的分类：

在变量定义 `T x = e` 中，如果在 `T` 的顶层增加或删除限定符或 attribute `Q` 之后变量定义的类型检查仍然通过，那么这样的 `Q` 是非粘性的 (non-sticky)，否则 `Q` 是粘性的 (sticky)。这里的"顶层"是针对指针类型而言，是指指针本身的修饰符而不是指针指向的数据类型的修饰符。对于指针之外的类型，所有的修饰符都视为顶层修饰符。

```c
// const 是非粘性限定符，因为新变量可以加也可以去除 const
const int v1 = ...;
int v2 = v1; // ok
int v3 = ...;
const int v4 = v3; // ok
```
```c
// _Borrow 是粘性限定符，因为新变量既不能加也不能去除 _Borrow
int * _Borrow p1 = ...;
int * p2 = p1; // error
int * p3 = ...;
int * _Borrow p4 = p3; // error
```

## 4. 并行并发

### 4.1. 无栈协程 ⚠️

> ⚠️ 警告
>
> 无栈协程目前是一个低优先级特性，可能存在错误和未定义的行为，请谨慎使用。

#### 4.1.1. 无栈协程简介

无栈协程与有栈协程调用栈由程序员显示分配的不同，协程的调用栈由运行时系统隐式管理的，协程本身不持有自己的调用栈，在切换协程时不需要保存和恢复整个调用栈，只保存协程执行状态。它是通过 `_Async/_Await` 关键字进行定义和调用。`_Async` 用来修饰异步函数，`_Await` 实现异步函数调用。

毕昇 C 的无栈协程目标是支持异步、高并发场景，例如 Web 服务器实现高并发网络通信、异步处理请求、 Web 应用程序的数据库连接池等。

#### 4.1.2. Future/PollResult标准库定义

##### 4.1.2.1. Future/PollResult定义

**Future** 用于描述某个计算（或任务）尚未结束，用一个对象来代理这个未知的结果，这个计算（或任务）可以暂停和恢复。

Future 的执行是通过调用 poll 函数实现的。

**PollResult** 即 poll 函数返回值，用于描述计算（或任务）执行状态以及结果。

```c
struct PollResult<T> {
    _Bool isPending; //isCompleted
    T res;
};

T struct PollResult<T>::is_pending(struct PollResult<T>* this) { ... }
struct PollResult<T> struct PollResult<T>::pending() { ... }
_Bool struct PollResult<T>::is_completed(struct PollResult<T> *this, T *out) { ... }
struct PollResult<T> struct PollResult<T>::completed(T result) { ... }

_Trait Future<T> {
    struct PollResult<T> poll(This* this);
    void free(This* this);
};
```

##### 4.1.2.2. Future/PollResult使用

协程的实现使用到 Future/PollResult 定义，其导入方式有系统默认导入和用户显式导入两种。

用户显式导入时需要引用头文件 `future.hbs`。文件安装在系统 /usr/include 默认搜索路径下（或者安装在指定目录）在编译时使用 -I 编译选项指定路径。

```c
#include  "future.hbs"
```

#### 4.1.3. 语法规则

1. 无栈协程只允许在毕昇 C 编译单元使用

2. 如果函数中使用了 `_Await` 关键字，那么这个函数必须用 `_Async` 修饰。`_Async` 函数内可以有 0,1...n 个 `_Await` 表达式

```c
_Async int TimeOut(int t) {
    return t;
}

_Async int getData1() {
    int t = _Await TimeOut(1000);
    return t;
}

_Async int getData2() {
    _Await getData1();
    _Await TimeOut(1000);
    _Await TimeOut(2000);
    return 0;
}
```

3. `_Async` 函数声明和实现可以分开

```c
#include "string.h"

_Async int ReadBuffer(char *str);

_Async int GetBufferSize() {
    char* Content;
    char ContentCopy[12] = "hello,word!";
    Content = ContentCopy;
    int size = _Await ReadBuffer(Content);
    return size;
}

_Async int ReadBuffer(char *str) {
    char *cstr = "hello,word!";
    if (strcmp(str, cstr) == 0)
      return sizeof(str);
    else return 0;
}
```

4. `_Async` 函数支持递归调用

```c
_Async int f(int n) {
    if (n == 0 || n == 1)
        return 1;
    int tmp = _Await f(n-1);
    return n*tmp;
}
```

5. `_Async` 关键字可以修饰成员函数

```c
_Async void int::g(int* this);

_Async int int::f() {
    int i = 1;
    _Await int::g(&i);
    _Await i.g();
    return 0;
}

_Async void int::g(int* this) {
    _Trait Future<int>* a = read(1);
    _Await a;
}
```

6. `_Async` 函数中可以出现多个不同或相同 `_Await` 表达式

```c
_Async void client1() {
    // client1 send message...
}

_Async void client2() {
    // client2 send message...
}

_Async int Server(int start) {
    // server receive message
    _Await client1();
    if (start < 20)
        _Await client2();
    return start;
}
```

7. `_Async` 函数不支持变量数组，即数组中含有变量

```c
_Async int f() {
    int *VarArray1[n]; // expected-error {{_Async function does not support VariableArrayType}}
    int VarArray2[3][2][n]; // expected-error {{_Async function does not support VariableArrayType}}
    int *VarArrayPtr[n][2][n][5]; // expected-error {{_Async function does not support VariableArrayType}}
    int Array[3]; // support
    int MultiArray[2][3][4][5]; // support
    return 0;
}
```

8. `_Await` 表达式不能出现在 if/while/for/do-while 等判断条件中

```c
_Async int read(int n) {
    // read data...
    return n;
}

_Async int getData() {
    int res = 0;
    if (_Await read(1)) { // expected-error {{_Await expression is not allowed to appear in condition statement of if statement}}
        res = _Await read(1);
    }

    if (res == 2) { // support
        res = _Await read(1);
    }
    return res;
}
```

9. `_Await` 表达式不能和“有副作用”的表达式（例如函数）并存

```c
_Async int read(int n) {
    // read data...
    return n;
}

int test(int a, int b) {
    return 42;
}

_Async int f() {
    test(_Await read(2), _Await read(2)); // expected-error {{_Await expression is not allowed to appear in function parameters}}
    test(t(), _Await read(2)); // expected-error {{_Await expression is not allowed to appear in function parameters}}
    test(3, _Await read(2)); // support
    return 0;
}
```

10. `_Await` 表达式不能出现在复合表达式中，例如：表达式中含有 +、-、*、/、%、&、|、>>、<< 等

```c
_Async int read(int n) {
    // read data...
    return n;
}

_Async int f() {
    int x = _Await read(2) + 3; // expected-error {{_Await expression is not allowed to appear in binary operator expression}}
    int y = _Await read(2); // support
    return 0;
}
```

11. `_Await` 表达式支持 `_Await` 多层嵌套调用

```c
_Async int test0(int n) {
    // read data...
    return n;
}

_Async int test1(int n) {
    // ...
    return n;
}

_Async int test2(int n) {
    // ...
    return n;
}

_Async int test3(int n1, int n2) {
    // ...
    return 0;
}

_Async int f() {
    int start = 0;
    int result1 = _Await test1(_Await test1(start));
    int result2 = _Await test1(_Await test2(start));
    int result3 = _Await test3(2, _Await test1(_Await test2(start)));
    return result1 + result2 + result3;
}
```

12. `_Await` 表达式可以出现在 return 语句中

```c
_Async int read(int n) {
    // read data...
    return n;
}

_Async int f() {
    return _Await read(2);
}
```

#### 4.1.4. 代码样例

```c
# include "future.hbs"
const int MAX = 3;

_Async int read(int a) {
    return 0;
}

_Async int f() {
    int *nptr = NULL;
    int  var[] = {10, 100, 200};
    int  i, *ptr;

    ptr = &var[MAX-1];
    for ( i = MAX; i > 0; i--)
    {
    ptr--;
    }
    int result = _Await read(1);
    result += *ptr;
    return result;
}

_Async void g(int start) {
    int result = start;
    for (int i = 0; i< start; i++) {
        int a = _Await f();
    }
}

int main() {
    _Trait Future<int>* this1 = f();
    this1->poll();
    this1->free();
    // 当 _Async 函数的返回类型是 void 时，我们需要用 struct Void 类型（会自动创建）来对 _Trait Future 实例化
    _Trait Future<struct Void>* this2 = g(5);
    this2->poll();
    this2->free();
    return 0;
}
```

## 5. 工具链

### 5.1. 源源变换

#### 5.1.1. 概述

对于一个毕昇 C 源代码文件，通常情况下只需要使用毕昇 C 编译器直接将其编译为对应的二进制代码并运行。
毕昇 C 编译器也提供了将编写的毕昇 C 源代码转换为等价的标准 C 代码的能力，该能力由编译选项`-rewrite-bsc`提供。
在编译时加上该编译选项后，编译会生成包含等价 C 代码的文件，该文件可再使用 gcc、clang 等编译器编译为目标代码。
一般而言，源源变换适用于如下场景：

1. 希望查看毕昇 C 代码对应的等价的 C 代码；
2. 基于现有的使用 C 语言开发的项目，使用毕昇 C 进行增量开发，但又希望依然使用原先的编译工具链进行编译；
3. 运行程序的目标平台不是毕昇 C 编译器所支持的标准后端时，也需要先将毕昇 C 代码转换为 C 代码，再使用支持目标平台的编译器编译 C 代码。

#### 5.1.2. 使用方式

毕昇 C 编译器的`-rewrite-bsc`编译选项的使用方式和 clang 原生的`-rewrite-objc`编译选项的用法相似。在编译想要被转换的毕昇 C 源码时加上`-rewrite-bsc`即可使用源源变换模式进行编译。

例如：如果你想要对`test.cbs`进行源源变换，那么在编译的时候使用如下命令即可在当前目录下得到一个名为`test.c`的 C 文件，文件的内容即为变换后的 C 源码。

```shell
clang -rewrite-bsc test.cbs
```

如果要变换的文件需要引用某些头文件，那么在源源变换时同样需要使用`-I`选项指定头文件搜索路径。例如如果`test.cbs`依赖于毕昇 C 标准库（后面的章节会具体说明），那么相应的编译命令为：

```shell
clang -rewrite-bsc test.cbs -I/path/to/libcbs/include
```

对于一个名为`xx.cbs`的毕昇 C 文件，源源变换生成的 C 文件的默认文件名为`xx.c`。
源源变换也支持使用`-o`指定输出的 C 文件名，如下示例就将源源变换生成的目标文件命名为`a.c`：

```shell
clang -rewrite-bsc test.cbs -o a.c
```

毕昇 C 编译器也支持同时对多个文件进行变换，不过多个文件同时变换时不支持通过`-o`指定输出的目录或名称，示例如下：

```shell
clang -rewrite-bsc boo.cbs foo.cbs
```

对于源源变换，还有以下几点需要说明和注意：

1. 使用源源变换模式进行编译时，编译器同样会像普通编译模式下那样先对要变换的文件进行词法、语法、语义的检查，对文件中的错误会编译报错，并且不会进行源源变换生成 C 文件。只有能正确通过编译的文件才会在源源变换模式下生成对应的 C 文件。
2. 对于非 cbs 后缀文件使用 -rewrite-bsc 选项，该选项会被忽略（除非添加`-x bsc`将文件按照毕昇 C 进行处理），并报如下 warning 。
    ```shell
    warning: ignoring '-rewrite-bsc' option because rewriting input type 'c' is not supported [-Woption-ignored]
    ```
3. 只需要对毕昇 C 源文件（cbs 文件）进行源源变换，不需要对毕昇 C 头文件（hbs 文件）进行变换。源源变换生成的 C 文件在后续编译时不再依赖任何 hbs 文件，原先 cbs 文件中依赖的 hbs 文件中的内容已经包含在了生成的 C 文件中。因此，可以直接编译生成的 C 文件并生成二进制代码。
4. 源源变换严格区分标准 C 头文件和 hbs 文件，但为方便用户使用，并不要求所有的 hbs 文件后缀名都为 .hbs。具体的区分规则为：
   - 以 .hbs 为后缀的是 hbs 文件
   - 以 .h 为后缀的头文件，且文件的第一行为`#pragma bsc`，则该文件也被视为 hbs 文件
   - 以 .h 为后缀的头文件，且该文件直接或间接包含了 hbs 文件，则该文件也被视为 hbs 文件

#### 5.1.3. 目标文件结构

对于源源变换，还需要对生成的 C 文件的结构进行说明。C 文件中的内容按照如下顺序排列：

1. 头文件包含。这里包含了所有需要引用的标准 C 的头文件，包括直接被 cbs 文件引用的头文件以及被 hbs 文件间接引用的头文件。由于 hbs 文件不再被目标文件依赖，因此目标代码中不会再包含对毕昇 C 头文件的引用。
2. 宏定义。这里包含了所有的 cbs 文件中定义的宏以及 cbs 文件引用的 hbs 文件中定义的宏。
3. 类型别名和枚举定义。这里包含了所有的类型别名定义以及枚举类型定义。如果一个类型别名是对 _Trait 的类型别名，那么它不会出现在目标文件中。如果一个类型别名是对匿名类型的类型别名，那么在目标文件中会为匿名类型加上 typedef 的类型别名作为类型名。如：
    ```c
    // 毕昇 C 文件中：
    typedef struct {
        char *buf;
        int len;
    } MSG;
    
    // 生成的 C 文件中：
    struct _TD_MSG;
    typedef struct _TD_MSG MSG;
    
    struct _TD_MSG {
        char *buf;
        int len;
    };
    ```
4. 类型定义。这里包含了所有 cbs 文件中以及 cbs 文件引用的 hbs 文件中的类型定义。由于毕昇 C 中有泛型类型，因此需要考虑到目标文件中类型定义的顺序问题。毕昇 C 编译器的源源变换采取的是一种类型拓扑排序的方案，保证在定义一个类型时，已经在前面包含了所有它依赖的类型的完整定义。如下用例展示了一个使用毕昇 C标准库构造出的`LinkedList<Vec<int>>`类型以及对应的目标文件中的类型定义顺序：
    ```c
    // 毕昇 C 文件中：
    #include "list.hbs"
    #include "vec.hbs"
    int main() {
        Vec<int> v1 = Vec<int>::new();
        Vec<int> v2 = Vec<int>::new();
        Vec<int> v3 = Vec<int>::new();
        for (int i = 0; i < 10; i = i + 1) {
            v1.push(i);
        }
        for (int i = 0; i < 10; i = i + 1) {
            v2.push(i);
        }
        for (int i = 0; i < 10; i = i + 1) {
            v3.push(i);
        }
        LinkedList<Vec<int>> l = LinkedList<Vec<int>>::new();
        l.push_back(v1);
        l.push_back(v2);
        l.push_back(v3);
        Vec<int> ele = l.pop_back();
        return 0;
    }
    
    // 编译命令：clang -rewrite-bsc main.cbs -I/path/to/libcbs/include
    // clang -rewrite-bsc bishengc_safety.cbs -o bishengc_safety.c
    // clang main.c bishengc_safety.c
    // 生成的 C 文件中的类型定义（省略其他代码）：
    struct RawVec_int {
        int *ptr;
        size_t cap;
    };
    struct LinkedList_struct_Vec_int {
        struct _BSC_ListNode_struct_Vec_int *head;
        struct _BSC_ListNode_struct_Vec_int *tail;
        size_t len;
    };
    struct Vec_int {
        struct RawVec_int buf;
        size_t len;
    };
    struct _BSC_ListNode_struct_Vec_int {
        struct _BSC_ListNode_struct_Vec_int *next;
        struct _BSC_ListNode_struct_Vec_int *prev;
        struct Vec_int element;
    };
    ```
5. 泛型函数、泛型结构体的扩展成员函数的声明。
6. 非泛型函数的定义。
7. 泛型函数、泛型结构体扩展的成员函数的定义。

### 5.2. 调试

支持毕昇c的基础调试功能；源源变换到标准c后，依旧支持对源文件的调试能力，方便程序调优与问题定位。

#### 5.2.1. 直接调试毕昇c源文件

这里的调试主要指gdb调试，能够设置断点，打印基础变量的值。标准c原有的类型，支持正确打印变量的值，毕昇c新增类型，如 _Owned struct，泛型等，调试时也能正确打印。

下面是一个例子：
```c
_Owned struct Person<T>{
_Public:
    char name[50];
    T age;
    ~Person(This this) {
    }
};

char* Person<T>::getName(This *this) {
    return this->name;
}

int Person<T>::getAge(This *this) {
    T a = this->age;
    return a;
}

int main() {
    Person<int> per = {"davi", 21};
    char* name = per.getName();
    int age = per.getAge();
    return 0;
}
```
完整的调试过程如下：

- 生成带调试信息的可执行文件：
  ```shell
  clang -g debug_demo.cbs -o debug_demo_cbs
  ```
  **注意：** clang默认生成gdwarf-5格式的调试文件，安装的gdb版本需不低于10.1，否则存在兼容性问题。另外，也可以加上`-gdwarf-4`编译选项，生成兼容性更好的gdwarf-4格式的调试文件：
  ```shell
  clang -g -gdwarf-4 debug_demo.cbs -o debug_demo_cbs
  ```

- 运行`gdb debug_demo_cbs`，进入gdb调试界面。

- 下面是一些常用的调试命令：

  输入`b main`，设置断点，输入`run`，运行程序，程序运行到断点处，输入`info locals`，查看局部变量的值，输入`p var`，打印变量`var`的值，输入`s`或`n`，步进下一行。


在上面这个调试用例中，记录了一些调试过程信息，如下：
  ```shell
  (gdb) b main
  Breakpoint 1 at 0x1162: file debug_demo.cbs, line 19.
  (gdb) r
  Starting program: /path/to/debug_demo 

  Breakpoint 1, main () at debug_demo.cbs:19
  19	    Person<int> per = {"davi", 21};
  (gdb) n
  20	    char* name = per.getName();
  (gdb) p per
  $1 = {name = "davi", '\000' <repeats 45 times>, age = 21}
  (gdb) s
  _ZN_ZTS6PersonIiEgetName (this=0x7fffffffdce0) at debug_demo.cbs:10
  10	        return this->name;
  (gdb) s
  main () at debug_demo.cbs:21
  21	    int age = per.getAge();
  (gdb) s
  _ZN_ZTS6PersonIiEgetAge (this=0x7fffffffdce0) at debug_demo.cbs:14
  14	        T a = this->age;
  (gdb) s
  15	        return a;
  (gdb) p a
  $2 = 21
  (gdb) s
  _ZN_ZTS6PersonIiE~Person (this=...) at debug_demo.cbs:5
  5	    ~Person(This this) {

  ...

  ```
  在调试中，`_Owned struct`类型的`per` 以及泛型`a` 的值被正确打印出来了。

  **注意：** 函数名称显示为诸如`_ZN_ZTS6PersonIiEgetName`，这是经过编译器名称修饰(`Mangle`)之后的，与原始名称存在差异。

#### 5.2.2. 源源变换后调试毕昇c源文件

将毕昇c源源变换为标准c后，可以直接调试生成的c文件。由于标准c与毕昇c间的关联信息缺失，调试中无法建立其与原始毕昇c之间的映射关系，调试友好性欠佳。在此背景下，我们建立了源源变换后c文件与原cbs文件之间的行号映射关系，从而支持源源变换后对毕昇c源文件的调试能力。

**注意：** 直接的调试对象仍是变换后的c文件，但调试过程中显示的是变换前的cbs文件，本质是建立了一定程度的行号映射关系。

##### 5.2.2.1. 单文件调试

仍以上一小节的cbs文件为例，尝试帮助开发者更好地理解这个调试特性。

完整的调试过程如下：
- 源源变换生成带行号映射关系的标准c文件：
  ```shell
  clang -rewrite-bsc -line debug_demo.cbs -o debug_demo.c
  ```

- 查看生成的c文件：
  ```c
  struct Person_int {
      char name[50];
      int age;
  };
  
  static char *struct_Person_int_getName( struct Person_int *this);
  
  static int struct_Person_int_getAge( struct Person_int *this);
  
  static void struct_Person_int_D( struct Person_int this);
  
  #line 18 "debug_demo.cbs"
  int main(void) {
      struct Person_int per = {"davi", 21};
      _Bool per_is_moved = 0;
      char *name = struct_Person_int_getName(&per);
      int age = struct_Person_int_getAge(&per);
      if (!per_is_moved)
          struct_Person_int_D(per);
      return 0;
  }
  
  #line 9 "debug_demo.cbs"
  static char *struct_Person_int_getName( struct Person_int *this) {
      return this->name;
  }
  
  #line 13 "debug_demo.cbs"
  static int struct_Person_int_getAge( struct Person_int *this) {
      int a = this->age;
      return a;
   }
  
  #line 5 "debug_demo.cbs"
  static void struct_Person_int_D( struct Person_int this) {
      _Bool this_is_moved = 0;
  }
  
  ```
  观察生成的c文件，可以发现，每段函数代码块前都插入了其在原始cbs文件中对应部分的开始行号，格式为
  ```c
  #line raw_number "debug_demo.cbs"
  ```
  其中 `raw_number`为起始行号，`"debug_demo.cbs"`为相对路径下原始cbs文件名。

- 生成带调试信息的可执行文件：
  ```shell
  clang -g debug_demo.c -o debug_demo_c
  ```

- 运行`gdb debug_demo_c`，进入gdb调试界面。

  此时，`gdb` 交互界面显示的是原始cbs文件中的内容和行号，而不是变换后的c文件中的行号。借助`gdb`的常用调试命令，可以在毕昇c原始代码中跳转，并打印一些变量值。
  
  **注意：** 源源变换时若采用相对路径，在调试时需要控制在同一相对路径下；若采用绝对路径，则无此问题。

- 记录了一些调试过程信息，如下：
  ```shell
  (gdb) b main
  Breakpoint 1 at 0x1152: file /path/to/debug_demo.cbs, line 19.
  (gdb) r
  Starting program: /path/to/debug_demo_c
  
  Breakpoint 1, main () at /path/to/debug_demo.cbs:19
  19	    Person<int> per = {"davi", 21};
  (gdb) s
  20	    char* name = per.getName();
  (gdb) s
  21	    int age = per.getAge();
  (gdb) s
  struct_Person_int_getName (this=0x7fffffffdcf0) at /path/to/debug_demo.cbs:10
  10	        return this->name;
  (gdb) s
  main () at /path/to/debug_demo.cbs:22
  22	    return 0;
  (gdb) s
  struct_Person_int_getAge (this=0x7fffffffdcf0) at /path/to/debug_demo.cbs:14
  14	        T a = this->age;
  (gdb) s
  15	        return a;
  (gdb) info locals
  a = 21
  (gdb) s
  main () at /path/to/debug_demo.cbs:23
  23	}
  (gdb) s
  24
  (gdb) info locals
  per = {name = "davi", '\000' <repeats 45 times>, age = 21}
  per_is_moved = false
  name = 0x7fffffffdcf0 "davi"
  age = 21
  (gdb) s
  struct_Person_int_D (this=...) at /path/to/debug_demo.cbs:6
  6	    }
  
  ...
  ```

##### 5.2.2.2. 多文件调试

当存在多文件引用时，调试时也能在多文件间正确跳转。例如，存在一个包含基本数学运算函数的源文件`basic_math.cbs`及其头文件`basic_math.hbs`，在`cacl_demo.cbs`中调用`basic_math`中的函数。
- 源文件

  `basic_math.cbs`
  ```c
  #include "basic_math.hbs"
  
  int struct MyStruct::add(int a, int b){
      int res = a + b;
      return res;
  }
  
  int struct MyStruct::subtract(int a, int b) {
      int res = a - b;
      return res;
  }
  
  int struct MyStruct::multiply(int a, int b) {
      int res = a * b;
      return res;
  }
  
  int struct MyStruct::divide(int a, int b) {
      if (b != 0) {
          return a/b;
      } else {
          return 0;
      }
  }
  ```

  `basic_math.hbs`
  ```c
  #ifndef REWRITE_H
  #define REWRITE_H
  
  struct MyStruct {
      int a;
      int b;
  };
  
  int struct MyStruct::add(int a, int b);
  int struct MyStruct::subtract(int a, int b);
  int struct MyStruct::multiply(int a, int b);
  int struct MyStruct::divide(int a, int b);
  
  T min<T>(T a, T b) {
      return a > b ? b : a;
  }
  
  T max<T>(T a, T b) {
      return a > b ? a : b;
  }
  
  #endif
  ```

  `cacl_demo.cbs`
  ```c
  #include "basic_math.hbs"
  
  int main() {
      struct MyStruct s = {4, 2};
      int r1 = struct MyStruct::add(s.a, s.b);
      int r2 = struct MyStruct::subtract(s.a, s.b);
      int r3 = struct MyStruct::multiply(s.a, s.b);
      int r4 = struct MyStruct::divide(s.a, s.b);
      int c1 = max<int>(s.a, s.b);
      int c2 = min<int>(s.a, s.b);
      return 0;
  }
  ```
- 源源变换
  ```shell
  clang -rewrite-bsc -line basic_math.cbs basic_math.hbs calc_demo.cbs
  ```
  变换后，生成了`basic_math.c`、`basic_math.h`与`calc_demo.c`，分别如下：
  
  `basic_math.c`
  ```c
  #include "basic_math.h"
  
  #line 3 "basic_math.cbs"
  int struct_MyStruct_add(int a, int b) {
      int res = a + b;
      return res;
  }
  
  #line 8 "basic_math.cbs"
  int struct_MyStruct_subtract(int a, int b) {
      int res = a - b;
      return res;
  }
  
  #line 13 "basic_math.cbs"
  int struct_MyStruct_multiply(int a, int b) {
      int res = a * b;
      return res;
  }
  
  #line 18 "basic_math.cbs"
  int struct_MyStruct_divide(int a, int b) {
      if (b != 0) {
          return a / b;
      } else {
          return 0;
      }   
  }
  ```
  `basic_math.h`
  ```c
  #ifndef REWRITE_H
  #define REWRITE_H
  
  struct MyStruct {
      int a;
      int b;
  };
  
  #line 9 "basic_math.hbs"
  int struct_MyStruct_add(int a, int b);
  
  #line 10 "basic_math.hbs"
  int struct_MyStruct_subtract(int a, int b);
  
  #line 11 "basic_math.hbs"
  int struct_MyStruct_multiply(int a, int b);
  
  #line 12 "basic_math.hbs"
  int struct_MyStruct_divide(int a, int b);
  #endif
  ```

  `calc_demo.c`
  ```c
  #include "basic_math.h"
  
  static int min_int(int a, int b); 
  
  static int max_int(int a, int b); 
  
  #line 3 "calc_demo.cbs"
  int main(void) {
      struct MyStruct s = {4, 2}; 
      int r1 = struct_MyStruct_add(s.a, s.b);
      int r2 = struct_MyStruct_subtract(s.a, s.b);
      int r3 = struct_MyStruct_multiply(s.a, s.b);
      int r4 = struct_MyStruct_divide(s.a, s.b);
      int c1 = max_int(s.a, s.b);
      int c2 = min_int(s.a, s.b);
      return 0;
  }
  
  #line 14 "./basic_math.hbs"
  static int min_int(int a, int b) {
      return a > b ? b : a;
  }
  
  #line 18 "./basic_math.hbs"
  static int max_int(int a, int b) {
      return a > b ? a : b;
  }
  ```
- 生成调试信息
  ```shell
  clang -g calc_demo.c basic_math.c -o calc_demo_c
  ```
- gdb调试
  ```shell
  gdb calc_demo_c
  ```
  调试中，可以正常跳转到原始`cbs`和`hbs`文件，部分调试过程示例如下：
  ```shell
  Breakpoint 1, main () at /path/go/calc_demo.cbs:4
  4	  struct MyStruct s = {4, 2};
  (gdb) n
  5	  int r1 = struct MyStruct::add(s.a, s.b);
  (gdb) s
  struct_MyStruct_add (a=4, b=2) at /path/go/basic_math.cbs:4
  4	  int res = a + b;
  (gdb) s
  5	  return res;
  (gdb) p res
  $1 = 6
  (gdb) c
  Continuing.
  
  Breakpoint 2, max_int (a=4, b=2) at ./basic_math.hbs:19
  19	  return a > b ? a : b;
  
  ...
  ```
  该调试特性支持的功能与问题，汇总如下：
- 调试的对象是变换后的标准c，不改其运行逻辑、变量信息等。
- 调试中显示的代码位置指向原始cbs文件，支持多源文件的调试跳转。
- 当源源变换前后代码行数存在差异、无法逐行映射时，例如 _Owned struct析构函数、 _Trait 等会生成新代码的特性，显示的调试位置可能不准确，需要开发者注意。


### 5.3. 编译选项

本节汇总毕昇 C 编译器提供的与毕昇 C 语言特性相关的编译选项。

#### 5.3.1. `-fbsc-experimental`

毕昇 C 的部分语言特性目前属于低优先级/实验特性。这些特性在手册中使用 ⚠️ 标记，尚未经过充分测试，且在未来可能发生重大变更。要启用这些特性，需要在编译时添加 `-fbsc-experimental` 选项：

```shell
clang -fbsc-experimental -fsyntax-only test.cbs
```

未添加该选项时，使用 ⚠️ 标记的特性会报错，并提示需要开启 `-fbsc-experimental`。

#### 5.3.2. `-fbsc-diag=default|exhaustive`

`-fbsc-diag` 用于选择毕昇 C 的诊断模式，默认值为 `default`。

- `default`：保持原有行为。毕昇 C 的静态分析采用整个编译单元级别的门控：一旦此前出现过非毕昇 C 分析产生的错误，后续函数不再进行 BSC 分析；泛型实例化报错时，也只通过 note 指出同一特化的第一个调用点。
- `exhaustive`：启用更详尽的诊断与更独立的分析：
  - BSC 静态分析改为按函数粒度执行。如果某个函数自身产生了导致 AST 无效的错误，则跳过该函数的分析；如果函数自身干净但 AST 因其它错误而不可靠，会给出相应 warning；否则即使编译单元前面存在无关错误，也继续对该函数进行分析。
  - 函数内依次运行的非空指针检查、所有权分析、借用检查相互独立：即使前一项分析在**当前函数**内报了错，后续分析仍会继续执行并报告各自的问题（`default` 模式下则会在前一项分析报错后停止后续分析）。
  - 泛型函数/泛型结构体成员函数实例化报错时，除了第一个调用点外，还会在**所有**使用同一特化的调用点处输出 note，便于定位所有传入了无效类型参数的调用处。

```shell
clang -fbsc-diag=exhaustive test.cbs
```

#### 5.3.3. `-nullability-check=safeonly|all`

用于控制非空指针检查（`_Nonnull`/`_Nullable`）的作用范围，默认值为 `safeonly`。详细介绍见 [3.5.9 非空指针检查的范围和控制选项](#359-非空指针检查的范围和控制选项)。

#### 5.3.4. `-uninit-check=safeonly|none|all`

用于控制初始化分析的作用范围，默认值为 `safeonly`。详细介绍见 [3.8.7 检查模式](#387-检查模式)。

#### 5.3.5. `-rewrite-bsc` 与 `-line`

- `-rewrite-bsc`：将毕昇 C 源代码源源变换为等价的标准 C 代码，详见 [5.1 源源变换](#51-源源变换)。
- `-line`：配合 `-rewrite-bsc` 使用，在变换生成的 C 代码中插入 `#line` 行号信息以支持调试，详见 [5.2 调试](#52-调试)。

#### 5.3.6. 编译器内部调试选项

以下选项主要用于毕昇 C 编译器自身的开发与调试，普通用户一般不需要使用。

- `-dump-bscir`：用于输出毕昇 C 的中间表示 BSCIR。该选项为 cc1 层选项，使用时会输出 BSCIR 而不再执行 BSC 静态分析。

  ```shell
  clang -cc1 -fsyntax-only -dump-bscir test.cbs
  ```

  在普通 driver 命令中可以通过 `-Xclang` 传递：

  ```shell
  clang -Xclang -dump-bscir -fsyntax-only test.cbs
  ```

## 6. 标准库

### 6.1. 安全API

#### 6.1.1. `safe_malloc`

`safe_malloc`是 BiShengC 语言提供的一个安全的内存分配函数。
该函数接收一个泛型类型`T`的变量，表示要分配的内存的大小以及分配后对内存的初始化。
该函数的返回值为`T * _Owned`类型，即指向分配好的堆内存的`_Owned`指针。
一些具体的使用例子如下。

在 C 语言中，如果我们需要申请一段堆内存，我们可以使用`malloc`函数进行分配，然后给该内存赋值，如：

```c
void example() {
    int *p = (int *)malloc(sizeof(int));
    *p = 2;
}
```

然而，这样分配的内存不会在`p`的作用域结束时检查是否调用了`free`进行释放，会造成内存泄漏。
此外，如果再使用一个指针也指向该内存，并在作用域结束时释放，则会出现重复释放的问题，如：

```c
void example() {
    int *p = (int *)malloc(sizeof(int));
    *p = 2;
    int *q = p;
    free(p);
    free(q); // error: double free!
}
```

使用 BiShengC 语言即可解决这种问题，相应的代码如下：

```c
_Safe void example(void) {
    int * _Owned p = safe_malloc(2);
    int * _Owned q = p;
    _Unsafe {
        safe_free((void * _Owned)q);
    }
}
```

在使用 BiShengC 语言改写后的代码中，如果我们在函数退出前什么都不做，则会出现编译错误`memory leak of value: 'q'`，避免了内存泄漏问题的发生；
如果我们在函数退出前同时调用`safe_free((void * _Owned)p)`和`safe_free((void * _Owned)q)`，则会出现编译错误`use of moved value: 'p'`，避免了重复释放问题的发生。

那么对于更为复杂的结构体类型，该如何正确使用`safe_malloc`进行内存分配呢？
对于结构体类型，需要首先在栈上构造出相应的变量，然后传给`safe_malloc`在堆上完成相应内存的分配，以下代码为具体示例：

```c
struct S {
    int * _Owned p;
    int * _Owned q;
};

_Safe void example(void) {
    struct S s = { .p = safe_malloc(1), .q = safe_malloc(2) };
    struct S * _Owned sp = safe_malloc(s);
    ...
}
```

#### 6.1.2. `safe_calloc`

`safe_calloc` 是 BiShengC 语言提供的一个安全的内存分配函数，其行为与 C 标准库的 `calloc` 类似。
该函数接收一个泛型类型参数 `T`，在堆上分配一块足以存放一个 `T` 类型对象的内存，并将该内存**零初始化**。
该函数的返回值为 `T * _Owned` 类型，即指向分配好的堆内存的 `_Owned` 指针。
当 `_Owned` 指针生命周期结束前，必须通过 `safe_free` 进行释放。

与 `safe_malloc` 不同，`safe_calloc` 不接受用于初始化的实参，所有字段（包括结构体成员与指针成员）均按零值初始化。
对于指针类型的成员，零初始化意味着其值为空指针。对不可被零初始化的类型使用 `safe_calloc` 将导致编译报错。

```c
#include "bishengc_safety.hbs"

_Safe void example(void) {
    int * _Owned p = safe_calloc<int>();
    // *p == 0

    struct S {
        int * _Owned _Nullable a;
        int * _Owned _Nullable b;
    };
    struct S * _Owned sp = safe_calloc<struct S>();
    // sp->a 与 sp->b 均为空指针

    ...
}
```

#### 6.1.3. `safe_free`

`safe_free`是 BiShengC 语言提供的一个安全的内存释放函数。
该函数接收一个`void * _Owned`类型的指针，表示要释放的内存的地址。
该函数的返回值为`void`类型。
因此，在调用`safe_free`进行释放前需要将`_Owned`指针显式地强制转换为`void * _Owned`类型，具体的转换规则可参考 [3.1.4.3](#3143-强制类型转换) 节。
一些具体的使用例子如下。

```c
struct S {
    int * _Owned p;
    int * _Owned q;
};

_Safe void example(void) {
    int * _Owned pa = safe_malloc(199);
    struct S s = { .p = safe_malloc(1), .q = safe_malloc(2) };
    struct S * _Owned sp = safe_malloc(s);
    _Unsafe {
        safe_free((void * _Owned)pa);
        safe_free((void * _Owned)sp->p);
        safe_free((void * _Owned)sp->q);
        safe_free((void * _Owned)sp); // 必须先释放 sp->p 和 sp->q，才能释放 sp
    }
}
```

#### 6.1.4. `safe_malloc_array`

`safe_malloc_array` 是 BiShengC 语言提供的用于分配数组的安全内存分配函数。
该函数接收一个泛型类型参数 `T`、数组长度 `size` 以及用于初始化每个元素的值 `initializer`，在堆上分配一块足以存放 `size` 个 `T` 类型对象的内存，并将每个元素初始化为 `initializer`。
该函数的返回值为 `T * _Owned _ArrayElem` 类型，即指向分配好的堆数组的 `_Owned _ArrayElem` 指针。
关于 `_Owned _ArrayElem` 指针的语义与使用限制，可参考 [3.4.1.1](#3411-_owned-_arrayelem-指针) 节。

```c
#include "bishengc_safety.hbs"

_Safe void example(void) {
    int * _Owned _ArrayElem arr = safe_malloc_array(10, 2);
    // arr[0] 至 arr[9] 的值均为 2

    arr[3] = 42;
    safe_free_array((void * _Owned _ArrayElem)arr);
}
```

当 `size` 为 0 时，该调用返回一个非空但不能解引用的指针。该指针也需要通过 `safe_free_array` 释放，否则仍视为内存泄漏。

`safe_malloc_array` 的实现通过 `malloc` 进行分配，因此由 `safe_malloc_array` 分配得到的 `_Owned _ArrayElem` 指针可以在转为裸指针后使用 `free` 释放；由 `malloc` 等分配函数分配得到的裸指针也可以在转为 `_Owned _ArrayElem` 指针后使用 `safe_free_array` 进行释放。

#### 6.1.5. `safe_free_array`

`safe_free_array` 是 BiShengC 语言提供的用于释放数组的安全内存释放函数。
该函数接收一个 `void * _Owned _ArrayElem` 类型的指针，表示要释放的堆数组。
该函数的返回值为 `void` 类型。
因此，在调用 `safe_free_array` 进行释放前需要将 `T * _Owned _ArrayElem` 指针显式地转换为 `void * _Owned _ArrayElem` 类型。

```c
#include "bishengc_safety.hbs"

_Safe void example(void) {
    int * _Owned _ArrayElem arr = safe_malloc_array(4, 7);
    safe_free_array((void * _Owned _ArrayElem)arr);
}
```

由于 `_Owned _ArrayElem` 指针不允许进行指针算术运算，在调用 `safe_free_array` 前必须保证传入的是未偏移的数组首地址，否则可能导致 invalid free。若需要对数组进行偏移访问，应先生成 `_Borrow _ArrayElem` 借用指针后再进行运算（参见 [3.4.1.1](#3411-_owned-_arrayelem-指针) 节）。

#### 6.1.6. `safe_calloc_array`

`safe_calloc_array` 是 BiShengC 语言提供的用于分配数组的安全内存分配函数，其行为与 C 标准库的 `calloc` 类似。
该函数接收一个泛型类型参数 `T` 以及数组长度 `size`，在堆上分配一块足以存放 `size` 个 `T` 类型对象的内存，并将所有元素**零初始化**。
该函数的返回值为 `T * _Owned _ArrayElem` 类型。
当 `_Owned _ArrayElem` 指针生命周期结束前，必须通过 `safe_free_array` 进行释放。

与 `safe_malloc_array` 不同，`safe_calloc_array` 不接受用于初始化每个元素的实参，所有元素均按零值初始化。
由于缺少初始化实参，调用 `safe_calloc_array` 时需要显式指定模板类型参数，例如 `safe_calloc_array<int>(10)`。

```c
#include "bishengc_safety.hbs"

_Safe void example(void) {
    int * _Owned _ArrayElem arr = safe_calloc_array<int>(10);
    // arr[0] 至 arr[9] 的值均为 0

    arr[5] = 100;
    safe_free_array((void * _Owned _ArrayElem)arr);

    int * _Owned _ArrayElem empty = safe_calloc_array<int>(0);
    safe_free_array((void * _Owned _ArrayElem)empty);
}
```

当 `size` 为 0 时，该调用返回一个非空但不能解引用的指针，与 `safe_malloc_array` 的行为一致，同样需要通过 `safe_free_array` 释放。

`safe_calloc_array` 的实现通过 `calloc` 进行分配，因此由 `safe_calloc_array` 分配得到的 `_Owned _ArrayElem` 指针可以在转为裸指针后使用 `free` 释放；由 `calloc` 等分配函数分配得到的裸指针也可以在转为 `_Owned _ArrayElem` 指针后使用 `safe_free_array` 进行释放。

#### 6.1.7. `safe_swap`

`safe_swap`是 BiShengC 语言提供的一个安全交换两个变量的值的函数。
该函数是一个泛型函数,接收两个类型为`T* _Borrow`类型的参数,即需要交换的变量的值的借用。
该函数的返回值为`void`类型,该 API 的主要作用为在交换两个变量的值时,同时能交换两个变量所拥有的所有权.
一个具体的使用例子如下。

```c
_Owned struct S {
_Public:
    int* _Owned p;
    int* _Owned q;
    ~S(S this) {
        safe_free((void* _Owned)this.p);
        safe_free((void* _Owned)this.q);
    }
};

_Safe void example(void) {
    S s1 = { .p = safe_malloc(1), .q = safe_malloc(2) };
    S s2 = { .p = safe_malloc(3), .q = safe_malloc(4) };
    safe_swap(&_Mut s1, &_Mut s2); // 交换后,s1.p为3,s1.q为4
}
```

#### 6.1.8. `forget`

`forget` 主要用于获取变量的所有权并且“忘记”它，该函数是一个泛型函数，接收一个类型为泛型类型`T`的变量，表示要“忘记”的值：
1. 如果该变量是 _Owned 指针，那么该指针指向的内存不会被释放；
2. 如果该变量是 _Owned struct 类型，那么不会调用其析构函数。

在一些特殊的场景，用户希望取得变量的所有权而不通过该变量来释放管理的底层资源（如堆内存或文件句柄，这些资源可能已经通过裸指针操作被转移或释放），例如：

```c
#include "bishengc_safety.hbs"
#include <string.h>
_Owned struct Resource {
_Public:
    char *_Owned s;
    ~Resource(This this) {
        safe_free((void *_Owned)this.s);
    }
};

void get_resource(char* val) {
    Resource r = { .s = safe_malloc<char>(100) };
    memcpy(val, (const void *)&r, sizeof(Resource)); // Resource中的资源被转移
    forget<Resource>(r); //此时 forget 函数会获取 r 的所有权，但是并不会调用 Resource 的析构函数来释放堆内存
}

int main() {
    char val[sizeof(Resource)];
    get_resource(val);
    return 0;
}
```

### 6.2. 安全数据结构

#### 6.2.1. `Vec`

`Vec`是 BiShengC 语言提供的安全动态数组类型,数组元素的数据存储在堆上，它是一个泛型数据结构，接受一个类型参数 T 表示其内部存储的数据的类型，其使用示例如下：

```c
#include "vec.hbs"

_Safe void example(void) {
    Vec<int> vec = Vec<int>::new(); // 分配一个空的动态数组
    vec.push(1); // 向数组中插入元素
    vec.push(2); // 向数组中插入元素

    size_t len = vec.length();
    int elem = *vec.get(0); // elem is 1

    vec.set(0, 7); // 将索引为0处的值置为7
    elem = *vec.get(0); // elem is 7

    vec.shrink_to_fit();
    // vec作用域结束时自动调用析构函数释放堆内存空间,无需手动释放
}
```

索引：
`Vec`目前不支持直接使用索引进行访问，但其提供了`set`和`get`等方法,可以传入想要访问的元素的索引，通过函数调用的方式进行访问。

容量及重新分配：
`Vec`的容量是为将来添加到`Vec`中的任何元素预先分配的内存空间大小，不要将其与`Vec`的长度向混淆，`Vec`的长度表示的是当前`Vec`内实际存储的元素的数量。
如果`Vec`的长度超过其容量，则容量会自动增长，且其元素也需要重新分配(这由Vec内部实现)。

注意：在使用`Vec<T>`时，需要保证 T 是 copy 语义的类型或 _Owned struct 类型，否则会编译期报错，因为对于其它类型，编译器无法知道应该如何清理内存。

`Vec`提供的对外接口及相应的使用用例如下：

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe size_t Vec<T>::capacity(const Vec<T>* _Borrow this)`|返回数组的容量|size_t cap = vec.capacity();|
|`_Safe void Vec<T>::clear(Vec<T>* _Borrow this)`|清空数组的所有元素|vec.clear();|
|`_Safe const T* _Borrow Vec<T>::get(const Vec<T>* _Borrow this, size_t index)`|获取数组中下标为index的元素的不可变借用(**要做边界检查**)|const int* _Borrow elem = vec.get(2);|
|`_Safe T* _Borrow Vec<T>::get_mut(Vec<T>* _Borrow this, size_t index)`|获取数组中下标为index的元素的可变借用(**要做边界检查**)|int* _Borrow elem = vec.get_mut(2);|
|`_Safe _Bool Vec<T>::is_empty(const Vec<T>* _Borrow this)`|判断数组是否为空|_Bool flag = vec.is_empty();|
|`_Safe size_t Vec<T>::length(const Vec<T>* _Borrow this)`|返回数组的长度|size_t len = vec.length();|
|`_Safe Vec<T> Vec<T>::new(void)`|创建一个空的数组|Vec<int> vec = Vec<int>::new();|
|`_Safe T Vec<T>::pop(Vec<T>* _Borrow this)`|弹出数组中最后一个元素(**要做边界检查**)|int last = vec.pop();|
|`_Safe void Vec<T>::push(Vec<T>* _Borrow this, T value)`|向数组的尾部插入一个值为value的元素|vec.push(2);|
|`_Safe T Vec<T>::remove(Vec<T>* _Borrow this, size_t index)`|从数组中移除下标为index的元素(**要做边界检查**)|int m = vec.remove(3);|
|`_Safe void Vec<T>::set(Vec<T>* _Borrow this, size_t index, T value)`|将数组中下标为index的元素置为value(**要做边界检查**)|vec.set(3, 5);|
|`_Safe void Vec<T>::shrink_to_fit(Vec<T>* _Borrow this)`|调整数组占用的内存空间,将容量缩减到数组的长度|vec.shrink_to_fit();|
|`_Safe Vec<T> Vec<T>::with_capacity(size_t cap)`|创建一个容量为cap的空数组|Vec<int> vec = Vec<int>::with_capacity(120);|

注：`Vec`提供的安全 API 内部实现了严格的边界访问检查逻辑，确保在使用这些 API 时不会出现越界访问的问题。当发生越界访问时，程序打印当前的函数调用栈，并终止执行。

#### 6.2.2. `String`

`String`是 BiShengC 语言提供的 C 风格的安全字符串类型，用于安全地管理分配在堆上的字符串。它拥有字符串内容的所有权，字符串的内容存储在堆分配的缓冲区中。其使用示例如下：

```c
String hello = String::from("Hello, world!");

hello.push('w');
hello.set(0, 'k');

String world = String::from("hello bishengc");
hello.equals(&_Const world);

String new_s = world.slice(1, 4);
```

内部表示：
`String`内部由三个部分组成：指向某些字节的指针、长度和容量。该指针指向`String`用于存储其数据的内部缓冲区，长度是当前存储在缓冲区中的字节数，容量是当前缓冲区的大小（以字节为单位）。因此，长度会始终小于或等于容量。存储字节的缓冲区始终分配在堆上。

`String`提供的对外接口及相应的使用用例如下：

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe char* _Borrow String::as_mut_str(String* _Borrow this)`|返回对字符串的可变借用|char* _Borrow str = s.as_mut_str();|
|`_Safe const char* _Borrow String::as_str(const String* _Borrow this)`|返回对字符串的不可变借用|const char* _Borrow str = s.as_str();|
|`_Safe char String::at(const String* _Borrow this, size_t index)`|返回字符串的下标为index处的值（**要做边界检查**）|char c = s.at(2);|
|`_Safe size_t String::capacity(const String* _Borrow this)`|返回字符串的容量|size_t cap = s.capacity();|
|`_Safe _Bool String::equals(const String* _Borrow this, const String* _Borrow other);`|比较两个字符串是否相等|_Bool flag = str1.equals(str2);|
|`_Safe size_t String::find(const String* _Borrow this, char c)`|查找字符串中是否有字符c，返回第一次找到时的下标，如果没有找到，则返回bsc_string_no_pos|size_t pos = s.find('A');|
|`_Unsafe String String::from(const char* str)`|根据字符串字面量创建字符串|String s = String::from("hello");|
|`_Safe const T* _Borrow String::get(const String* _Borrow this, size_t index)`|获取字符串中下标为index的元素的不可变借用(**要做边界检查**)|const char* _Borrow elem = s.get(2);|
|`_Safe T* _Borrow String::get_mut(String* _Borrow this, size_t index)`|获取字符串中下标为index的元素的可变借用(**要做边界检查**)|char* _Borrow elem = s.get_mut(2);|
|`_Safe _Bool String::is_empty(const String* _Borrow this)`|判断字符串是否为空|_Bool flag = s.is_empty();|
|`_Safe size_t String::length(const String* _Borrow this)`|返回字符串的长度|size_t len = s.length();|
|`_Safe String String::new(void)`|创建一个空的字符串|String s = String::new();|
|`_Safe void String::push(String* _Borrow this, char value)`|向字符串的尾部插入一个值为value的元素|s.push('h');|
|`_Safe void String::set(String* _Borrow this, size_t index, char value)`|将字符串中下标为index的元素置为value(**要做边界检查**)|s.set(3, '5');|
|`_Safe void String::shrink_to_fit(String* _Borrow this)`|调整字符串占用的内存空间,将容量缩减到字符串的长度|s.shrink_to_fit();|
|`_Safe String String::slice(const String* _Borrow this, size_t start, size_t length);`|字符串切片，如果 start 大于字符串的长度，则会触发越界；对于 length，如果start + length 大于字符串的长度，则字符串切片只会取到字符串的结尾处|String new_string = s.slice(0, 5);|
|`_Safe String String::with_capacity(size_t cap)`|创建一个容量为cap的空字符串|String s = String::with_capacity(20);|

注：`bsc_string_no_pos`实际上是一个很大的 size_t 类型的值，即 SIZE_MAX。

#### 6.2.3. `Slice`

`Slice`是 BiShengC 语言提供的不可变切片类型，用于对一段连续的且类型相同的内存进行读操作。其使用示例如下：

```c
#include "slice.hbs"

int main() {
  int arr[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  Slice<int> slice = Slice<int>::new(&_Const *arr, 5);
  const int *_Borrow _Nonnull first = slice.get(2);
  if (*first == 3) {
    printf("The third element of the slice is 3\n");
  }
  return 0;
}
```

索引：
`Slice`目前不支持直接使用索引进行访问，但其提供了`get`等方法,可以传入想要访问的元素的索引，通过函数调用的方式进行访问。在访问`Slice`的元素时，会做**边界检查**。

`Slice`提供的对外接口及相应的使用用例如下：

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Unsafe Slice<T> Slice<T>::new(const T *_Borrow _Nonnull ptr, size_t len)`|根据指针和长度创建切片|Slice<int> slice = Slice<int>::new(&_Const *arr, 5);|
|`_Safe Slice<T> Slice<T>::sub(This this, size_t start, size_t end)`|从现有的切片中创建子切片|Slice<int> sub = slice.sub(0, 5);|
|`_Safe const T *_Borrow _Nonnull Slice<T>::get(This this, size_t index)`|返回切片中下标为index的元素的不可变借用|const int *_Borrow _Nonnull first = slice.get(0);|
|`_Safe size_t Slice<T>::length(This this)`|返回切片长度|size_t len = slice.length();|
|`_Safe _Bool Slice<T>::is_empty(This this)`|判断切片是否为空|_Bool is_empty = slice.is_empty();|
|`_Unsafe const T *_Nonnull Slice<T>::as_ptr(This this)`|返回切片中保存的裸指针|const T *_Nonnull ptr = slice.as_ptr();|

#### 6.2.4. `SliceMut`

`SliceMut`是 BiShengC 语言提供的可变切片类型，用于对一段连续的且类型相同的内存进行读写操作。其使用示例如下：

```c
#include "slice.hbs"

int main() {
  int arr[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  SliceMut<int> slice = SliceMut<int>::new(&_Const *arr, 5);
  const int *_Borrow _Nonnull first = slice.get(2);
  *first = 5;
  if (*first == 5) {
    printf("The third element of the slice is 5\n");
  }
  return 0;
}
```

索引：
`SliceMut`目前不支持直接使用索引进行访问，但其提供了`set`和`get`等方法,可以传入想要访问的元素的索引，通过函数调用的方式进行访问。在访问`SliceMut`的元素时，会做**边界检查**。

`SliceMut`提供的对外接口及相应的使用用例如下：

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Unsafe SliceMut<T> SliceMut<T>::new(T *_Borrow _Nonnull ptr, size_t len)`|根据指针和长度创建可变切片|SliceMut<int> slice = SliceMut<int>::new(&_Mut *arr, 5);|
|`_Safe Slice<T> SliceMut<T>::sub(This this, size_t start, size_t end)`|从现有的切片中创建不可变子切片|Slice<int> sub = slice.sub(0, 4);|
|`_Safe SliceMut<T> SliceMut<T>::sub_mut(This this, size_t start, size_t end)`|从现有的切片中创建可变子切片|SliceMut<int> sub_mut = slice.sub_mut(0, 4);|
|`_Safe const T *_Borrow _Nonnull SliceMut<T>::get(This this, size_t index)`|返回切片中下标为index的元素的不可变借用|const int *_Borrow _Nonnull first = slice.get(0);|
|`_Safe T *_Borrow _Nonnull SliceMut<T>::get_mut(This this, size_t index)`|返回切片中下标为index的元素的可变借用|int *_Borrow _Nonnull first = slice.get_mut(0);|
|`_Safe size_t SliceMut<T>::length(This this)`|返回切片长度|size_t len = slice.length();|
|`_Safe _Bool SliceMut<T>::is_empty(This this)`|判断切片是否为空|_Bool is_empty = slice.is_empty();|
|`_Unsafe const T *_Nonnull SliceMut<T>::as_ptr(This this)`|返回切片中保存的裸指针|const T *_Nonnull ptr = slice.as_ptr();|
|`_Unsafe T *_Nonnull SliceMut<T>::as_mut_ptr(This this)`|返回切片中保存的裸指针|T *_Nonnull ptr = slice.as_mut_ptr();|

#### 6.2.5. LinkedList

##### 6.2.5.1. 概述

LinkedList是由双向链表来实现的，支持前后两种移动方向。

注意：在使用`LinkedList<T>`时，需要保证 T 是 copy 语义的类型或 _Owned struct 类型，否则会编译期报错，因为对于其它类型，编译器无法知道应该如何清理内存。

##### 6.2.5.2. 头文件

```c
#include "list.hbs"
```

##### 6.2.5.3. API

| 对外接口                                             | 接口功能                                                     | 代码示例                                                     |
| ---------------------------------------------------- | ------------------------------------------------------------ | ------------------------------------------------------------ |
| LinkedList<T> LinkedList<T>::new()                   | 创建一个链表对象。                                           | #include "list.hbs"<br />// 新增int类型链表对象<br />LinkedList<int> list = LinkedList<int>::new(); |
| void LinkedList<T>::push_back(T el)                  | 向链表尾端插入一个数据。                                     | list.push_back(5); // 向链表尾插入数据5                      |
| void LinkedList<T>::push_front(T el)                 | 向链表表头插入一个数据。                                     | list.push_front(6); // 向链表头插入数据6                     |
| size_t LinkedList<T>::length()                       | 返回链表中已有数据个数。                                     | assert(2 == list.length());                                  |
| _Bool LinkedList<T>::is_empty()                      | 判断表是否为空表。                                           | list.push_back(4); <br />assert(0 == list.is_empty())        |
| T LinkedList<T>::pop_back()                          | 返回表尾数据，并将该数据从链表中删除。表不可以为空表。       | assert(5 == list.pop_back());                                |
| T LinkedList<T>::pop_front()                         | 返回表头数据，并将该数据从链表中删除。表不可以为空表。       | assert(6 == list.pop_front());                               |
| void LinkedList<T>::remove(T el)                     | 删除链表中所有指定数据。                                     | list.push_back(4);<br />list.remove(4); // 删除链表中所有值为4的元素 |
| void LinkedList<T>::clear()                          | 删除链表中所有数据。                                         | list.clear();                                                |
| T LinkedList<T>::front()                             | 返回表头数据，表不可以为空表。                               | list.push_front(3);<br />assert(3 == list.front())           |
| T LinkedList<T>::back()                              | 返回表尾数据，表不可以为空表。                               | list.push_back(3); <br />assert(3 == list.back())            |
| _Bool LinkedList<T>::contains(T el)                  | 检查表是否包含指定数据。                                     | list.push_back(6); <br />assert(1 == list.contains(6))       |
| LinkedList<T> LinkedList<T>::split_off(size_t index) | 在索引处将链表拆分为两个链表，<br />索引值不能大于链表中数据个数，<br />新链表包含索引值以及往后的数据。<br />若索引值为0，则旧链表将为空表，<br />若索引值等于表数据个数，则新链表将为空。 | LinkedList<int> l = LinkedList<int>::new();<br />l.push_back(5);<br />l.push_back(6);<br />l.push_front(4);<br />l.push_front(3);<br />LinkedList<int> j = l.split_off(2);<br />// 链表被拆为l和j两个表<br />assert(2 == l.length());      // 3 4<br />assert(2 == j.length());      // 5 6 |

#### 6.2.6. `Option`

`Option`是 BiShengC 语言提供的用于处理可选值的一个安全数据结构，用来表示一个值可能存在或不存在这两种情况。
它是一个泛型数据结构，具有一个泛型参数`T`，用于表示其存储的可选值的类型。使用`Option`可以安全地处理一些函数的返回值，避免使用空指针等数据结构来表示一个值不存在的情况。
`Option`有两种状态，即`Some`和`None`，`Some`状态中会包含所需要的类型的值，而`None`状态中没有存储相应的值。
它的一个使用示例如下：

```c
#include "option.hbs" // Option类型声明在该头文件中，使用时需包含该头文件

Option<size_t> string_find(String str) {
    size_t pos = str.find('k');
    if (pos == bsc_string_no_pos) {
        return Option<size_t>::None(); // 如果没有找到k，则返回None
    } else {
        return Option<size_t>::Some(pos); // 如果找到了k，则返回Some，且Some中包含相应的值pos
    }
}

void use_option() {
    size_t pos = -1;
    String s = String::from("hello");
    Option<size_t> res = string_find(s);
    if (res.is_some()) { // 判断res是Some还是None
        pos = option_unwrap(res); // 对于Some，则调用option_unwrap获取其中的值
    } else {
        return; // 对于None，则不做处理
    }
}
```

这个例子中首先定义了一个函数`string_find`，对`String`的`find`方法进行了封装，用于处理找到字符k和没有找到字符k的情况。接下来在使用处，可以使用`is_some`方法处理返回的`Option<size_t>`类型的值，从而获取里面的数据或者不做处理。这种写法可以安全地处理一些函数的返回值，提高程序的安全性。

`Option`是一个 _Owned struct类型的数据结构，因此其自带析构函数，可以安全地释放其所占用的内存空间，无需使用者进行手动内存释放。

注意：在使用`Option<T>`时，需要保证 T 是 copy 语义的类型或 _Owned struct 类型，否则会编译期报错，因为对于其它类型，编译器无法知道应该如何清理内存。

`Option`提供的对外接口及相应的使用用例如下：

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe _Bool Option<T>::is_none(const Option<T>* _Borrow this)`|判断`Option`是否为`None`，若是则返回1，否则返回0|_Bool flag = option.is_none();|
|`_Safe _Bool Option<T>::is_some(const Option<T>* _Borrow this)`|判断`Option`是否为`Some`，若是则返回1，否则返回0|_Bool falg = option.is_some();|
|`_Safe Option<T> Option<T>::Some(T t)`|创建一个状态为`Some`的`Option`值，其中包含的`T`类型的结果的值为`t`|Option<size_t> option = Option<size_t>::Some(3);|
|`_Safe Option<T> Option<T>::None(void)`|创建一个状态为`None`的`Option`值，其中不包含`T`的类型的结果值|Option<size_t> option = Option<size_t>::None();|
|`_Safe T option_unwrap<T>(Option<T> option)`|展开option，从中取出存储的T类型的值，对于`Some`可以成功取出`T`类型的值，对于`None`则会导致运行时终止|size_t index = option_unwrap(option);|

注：`option_unwrap`函数并非`Option`类型的成员方法，且其再展开`None`时会运行时终止，因此建议在调用该函数前使用`is_some`或`is_none`对`Option`的状态先进行判断。

#### 6.2.7. `HashMap`

`HashMap`是 BiShengC 语言提供的安全哈希表类型，哈希表的键和值都存储在堆上，它是一个泛型数据结构，具有三个泛型参数`K`、`V`和`S`。
其中`K`代表的是键的类型，`V`代表的是值的类型，而`S`代表的是该`HashMap`所使用的哈希函数。

我们可以用各种类型来作为键的类型，包含除float和double以外的各种基本类型，以及自定义的数据类型。
在将一个类型作为键的类型时，该类型必须实现了`hash`和`equals`这两个方法。BiShengC 已经为基本类型提供了这两个方法，无需使用者再次手动实现。

注意：在使用`HashMap<K, V>`时，需要保证 K 和 V 是 copy 语义的类型或 _Owned struct 类型，否则会编译期报错，因为对于其它类型，编译器无法知道应该如何清理内存。

对于哈希函数，BiShengC 提供了一个`SipHasher13`作为默认的哈希函数。该类型有两个方法用于创建其实例：

|对外接口|接口功能|代码示例|
|---|---|---|
|`SipHasher13 SipHasher13::new()`|创建默认的`SipHasher13`|SipHasher13 sh = SipHasher13::new();|
|`SipHasher13 SipHasher13::new_with_keys(uint64_t key0, uint64_t key1)`|使用`key0`和`key1`创建`SipHasher13`，BiShengC 还提供了`RandomState`类型，用于创建随机的`key0`和`key1`值|RandomState rs = RandomState::new();<br/>SipHasher13 sh = SipHasher13::new_with_keys(rs.k0, rs.k1);|

`HashMap`的一个使用实例如下：

```c
#include "hash_map.hbs" // HashMap类型声明在该头文件中，使用时需包含该头文件

// 使用HashMap来统计一个数组中各个值出现的次数
void hash_map_example(Vec<int> vec) {
    HashMap<int, int, SipHasher13> map = HashMap<int, int, SipHasher13>::with_hasher(SipHasher13::new()); // 创建HashMap

    for (size_t i = 0; i < vec.length(); i++) {
        const int* _Borrow cur = vec.get(i);
        if (map.contains_key(cur)) { // 判断map中是否已经有cur
            int* _Borrow v = map.get_mut(cur); // 获取键对应的值的可变借用
            *v = *v + 1; // 更新相应的值
        } else {
            int k = *cur;
            map.insert(k, 1); // 向map中插入键值对
        }
    }

    _Bool empty_flag = map.is_empty(); // 判断map是否为空
    int x = 3;
    _Bool key_flag = map.contains_key(&_Const x); // 判断map是否有键3
    Option<int> removed = map.remove(&_Const x);
    if (removed.is_some()) {
        int v = option_unwrap(removed);
    }
    map.clear(); // 清空map的所有元素
}
```

`HashMap`提供的对外接口及相应的使用用例如下：

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe size_t HashMap<K, V, S>::capacity(const HashMap<K, V, S>* _Borrow this)`|返回哈希表的容量|size_t cap = map.capacity();|
|`_Safe void HashMap<K, V, S>::clear(HashMap<K, V, S>* _Borrow this)`|清空哈希表的所有键值对，但表的容量保持不变|map.clear();|
|`_Safe _Bool HashMap<K, V, S>::contains_key(const HashMap<K, V, S>* _Borrow this, const K* _Borrow k)`|判断哈希表是否存在值为\*k的键|int x = 1;<br/>_Bool flag = map.contains_key(&_Const x);|
|`_Safe Option<V* _Borrow> HashMap<K, V, S>::get_mut(HashMap<K, V, S>* _Borrow this, const K* _Borrow k)`|获取值为\*k的键对应的值的可变借用，若表中不存在键\*k，则返回None|int x = 1;<br/>int* _Borrow v = map.get_mut(&_Const x);|
|`_Safe void HashMap<K, V, S>::reserve(HashMap<K, V, S>* _Borrow this, size_t additional)`|调整哈希表的容量，使其调整后在不扩容的情况下能至少再存入additional个元素（一般来说，该方法无需手动调用，在调用insert时会被隐式调用一次）|map.reserve(1);|
|`_Safe Option<V> HashMap<K, V, S>::insert(HashMap<K, V, S>* _Borrow this, K k, V v)`|向哈希表中插入键为k、值为v的键值对|map.insert(1, 2);|
|`_Safe _Bool HashMap<K, V, S>::is_empty(const HashMap<K, V, S>* _Borrow this)`|判断哈希表是否为空|_Bool empty map.is_empty();|
|`_Safe size_t HashMap<K, V, S>::length(const HashMap<K, V, S>* _Borrow this)`|返回哈希表中存储的键值对的数量|size_t len = map.length();|
|`_Safe Option<V> HashMap<K, V, S>::remove(HashMap<K, V, S>* _Borrow this, const K* _Borrow k)`|从哈希表中移除键为\*k的键值对，并返回对应的值，如果哈希表不存在键\*k，则返回None|int x = 3;<br/>Option<int> removed = map.remove(&_Const x);<br/>if (removed.is_some()) { int y = option_unwrap(removed); }|
|`_Safe HashMap<K, V, S> HashMap<K, V, S>::with_capacity_and_hasher(size_t cap, S hash_builder)`|创建初始容量为cap、哈希函数为hash_builder的哈希表|HashMap<int, int, SipHasher13> map = HashMap<int, int, SipHasher13>::new_with_cap_and_hasher(3, SipHasher13::new());|
|`_Safe HashMap<K, V, S> HashMap<K, V, S>::with_hasher(S hash_builder)`|创建初始容量为0，哈希函数为hash_builder的哈希表|HashMap<int, int, SipHasher13> map = HashMap<int, int, SipHasher13>::new_with_hasher(SipHasher13::new());|

### 6.3. 智能指针

#### 6.3.1. 概述

BiShengC 的所有权机制要求一个值只能有一个所有者，然而，我们考虑以下场景：
1. 在图数据结构中，多个边可能指向相同的节点，这个节点为所有指向它的边所共有，该节点直到没有边指向它时，才能被释放清理
2. 当我们希望在堆上分配一些内存供程序的多个部分读取，而且无法在编译时确定程序的哪一部分会最后结束使用它的时候，这部分内存直到最后一个部分使用结束时，才能被释放清理

为解决此类问题，需要允许一个值在同一时刻拥有多个所有者，因此 BSC **在标准库中提供 `Rc<T>` 类型来实现所有权的共享，它是一种智能指针，指向被共享的数据**。为提高 Rc 的安全性，BSC 同时提供了 `Weak<T>` 来避免循环引用造成的内存泄漏问题，也提供了 `Cell<T>` 和 `RefCell<T>` 与 Rc 组合使用来实现 Rc 指向数据的可变性。

#### 6.3.2. 使用 `Rc<T>` 共享数据

Rc 是引用计数（reference counting）的缩写，通过记录数据被引用的次数，来确定数据是否正在被使用，引用的数量就相当于所有者的数量。**如果引用计数变为 0，就意味着被引用数据可以被清理，此时 Rc 会自动调用数据的析构函数，避免内存泄漏。**

注意：在使用 `Rc<T>` 时，需要保证 T 是 copy 语义的类型或 _Owned struct 类型，否则会编译期报错，因为对于其它类型，编译器无法知道应该如何清理内存。

`Rc<T>` 的使用方法是：
1. 调用 new 方法来创建 Rc，该方法会分配堆内存，并将所要引用的数据存储在堆上
2. 调用 clone 方法可以从已有 Rc 得到另一个 Rc，该方法不执行深拷贝，仅仅创建另一个指向被引用数据的指针
3. 调用 deref 方法可以获取 Rc 所指向数据的不可变借用

我们通过以下的例子来学习 Rc 的使用：
假如一个班上有若干学生，他们共享一份成绩单，这份成绩记录文件就是需要被共享的数据资源，现在我们读取该文件来获取 1 号学生和 2 号学生的成绩：
```C
#include "rc.hbs"

_Owned struct ScoreRecord {  //学生成绩记录文件
    FILE *fp;
    ~ScoreRecord(This this) {
        fclose(this.fp);
    }
};

_Owned struct Student {
    unsigned student_id;    //学生id
    Rc<ScoreRecord> scores; //假设学生成绩记录文件为所有学生所共有
};

// 打开文件
ScoreRecord ScoreRecord::open(String filename);
// 读取文件第 id 行内容
String ScoreRecord::read(const This *_Borrow this, unsigned id);

// 获取 id 号学生的成绩
String Student::get_score(const This *_Borrow this) {
    const ScoreRecord *_Borrow scores = this->scores.deref(); 
    return scores->read(this->id);
}

int main() {
    ScoreRecord scores = ScoreRecord::open(String::from("scores.txt"));

    // student1 和 student2 共同拥有成绩文件的所有权
    Rc<ScoreRecord> rc1 = Rc<ScoreRecord>::new(scores);
    Rc<ScoreRecord> rc2 = rc1.clone()；
    Student student1 = { .id = 1, .scores = rc1 };
    Student student2 = { .id = 2, .scores = rc2 };
    // 此时共享文件的引用计数为 2，因为它有 2 个所有者

    print("学生1的成绩为：" + student1.get_score());
    print("学生2的成绩为：" + student2.get_score());

    return 0;
}   // 共享文件被使用完毕，引用计数变为 0，此时 Rc 会自动调用 ～ScoreRecord 来关闭文件
```

#### 6.3.3. 引用计数

让我们通过以下案例来观察 `Rc<T>` 在创建、克隆和走出作用域时引用计数的变化。
```C
int main() {
    Rc<int> rc1 = Rc<int>::new(5);
    printf("ref count after creating rc1 = %d\n", rc1.strong_ref_count());
    Rc<int> rc2 = rc1.clone();
    printf("ref count after creating rc2 = %d\n", rc1.strong_ref_count());
    {
        Rc<int> rc3 = rc1.clone();
        printf("ref count after creating rc3 = %d\n", rc1.strong_ref_count());
    }
    printf("ref count after rc3 goes out of scope = %d\n", rc1.strong_ref_count());
    return 0;
}
```
这段代码会打印出：
```
ref count after creating rc1 = 1
ref count after creating rc2 = 2
ref count after creating rc3 = 3
ref count after rc3 goes out of scope = 2
```
我们能够看到 rc1 的初始引用计数为 1，随着每次调用 clone，计数会增加 1。当 rc3 离开作用域时，计数减 1。不必像调用 clone 增加引用计数那样调用一个函数来减少计数，因为 `Rc<T>` 析构函数的实现可以保证当一个 Rc 离开作用域时自动减少引用计数。

从这个例子我们所不能看到的是，在 ref_count 函数的结尾处，随着 rc1、rc2 离开作用域，计数会降为 0，其指向的数据也将被清理，这一清理操作也是通过 `Rc<T>` 的析构函数来自动实现的。

#### 6.3.4. `Cell<T>`/`RefCell<T>` 与内部可变性

通过 deref 方法可以获取 Rc 所指向数据的不可变借用，这允许在程序的多个部分之间只读地共享数据。如果 `Rc<T>` 也允许多个可变借用，会违反 BSC 的借用规则：不能同时存在对同一数据的多个可变借用。但是在实际应用场景，修改数据是不可避免的。在这一部分，我们将讨论内部可变性模式和 Cell/RefCell 类型，它们**可以与 Rc 结合使用来修改 Rc 所指向的数据**。

BSC 编译器会在编译时对借用规则进行严格的检查，它可能会拒绝一个正确的程序，这往往会让用户痛苦不堪。因此在标准库中提供了 `Cell<T>` 和 `RefCell<T>` 来实现内部可变性：在拥有不可变借用的同时修改目标数据！对于正常的代码实现来说，这个是不可能做到的（要么一个可变借用，要么多个不可变借用）。

##### 6.3.4.1. `Cell<T>`

`Cell<T>` 用于获取它内部包裹的值的拷贝或直接修改内部值，适用于 Copy 语义的类型，例如 int、float 等基本数据类型或 struct 类型。
```C
void cell_example() {
    Cell<int> c = Cell<int>::new(5);
    printf("Value in cell is: %d\n", c.get()); // get 方法可以获取 cell 内部包裹的值的拷贝
    c.set(10);   // set 方法可以直接修改 cell 内部包裹的值
    printf("Value in cell is: %d\n", c.get());
}
```

##### 6.3.4.2. `RefCell<T>`

`RefCell<T>` 用于获取它内部包裹的值的可变或不可变借用，它实际上**并没有解决可变借用和不可变借用可以共存的问题，只是将报错从编译期推迟到运行时 abort**。

通过使用 `RefCell<T>` 的 borrow_mut 和 borrow_immut 方法，来尝试在运行时获取借用，如果借用成功，返回 `RefMut<T>` 或 `RefImmut<T>` 类型的值，否则会导致运行时 abort。规则是：
1. borrow_mut 方法用于获取 `RefMut<T>`，如果当前作用域内存在**任何其它借用**，则借用失败
2. borrow_immut 方法用于获取 `RefImmut<T>`，如果当前作用域存在**任何其它可变借用**，则借用失败

`RefMut<T>` 和 `RefImmut<T>` 是 `RefCell<T>` 的辅助数据结构，它们的 deref 方法可以分别获取 RefCell 内部值的可变和不可变借用。
```C
void refcell_example() {
    RefCell<int> c = RefCell<int>::new(5);

    // 通过 RefCell 的 borrow_mut 方法获得 RefMut：
    RefMut<int> ref_mut_c1 = c.borrow_mut();

    // 通过 RefMut 的 deref 方法获得 RefCell 内部值的可变借用：
    int* _Borrow mut_p1 = ref_mut_c.deref();

    // 通过可变借用修改内部值：
    *mut_p1 = 10;  

    // 再次尝试获取可变借用
    RefMut<int> ref_mut_c2 = c.borrow_mut(); //运行时abort，因为同时存在两个可变借用
}
```

#### 6.3.5. Rc 和 RefCell 相结合来实现共享数据的修改

上面的读取学生成绩的案例我们只对数据进行了读操作，有了 RefCell，我们可以实现对共享数据的修改，以下例子实现了对成绩数据的读取和更新：
```C
#include "rc.hbs"
#include "cell.hbs"

_Owned struct ScoreRecord {  //学生成绩记录文件
    FILE *fp;
    ~ScoreRecord(This this) {
        fclose(this.fp);
    }
};

_Owned struct Student {
    unsigned student_id;
    Rc<RefCell<ScoreRecord>> scores; //将需要被修改的共享数据用 RefCell 进行包装
};

// 打开文件
ScoreRecord ScoreRecord::open(String filename);
// 读取文件第 id 行内容
String ScoreRecord::read(const This *_Borrow this, unsigned id);
// 更新文件第 id 行内容
void ScoreRecord::update(This *_Borrow this, unsigned id, String new);

// 获取 id 号学生的成绩
String Student::get_score(const This *_Borrow this) {
    // RefCell 的 borrow_immut 方法获取不可变借用
    RefImmut<ScoreRecord> ref_scores = this->scores.deref()->borrow_immut(); 
    const ScoreRecord *_Borrow scores = ref_scores.deref();
    return scores->read(this->id);
}

// 更新 id 号学生的成绩
String Student::update_score(const This *_Borrow this, String new_score) {
    // RefCell 的 borrow_mut 方法获取可变借用
    RefMut<ScoreRecord> ref_scores = this->scores.deref()->borrow_mut(); 
    ScoreRecord *_Borrow scores = ref_scores.deref();
    return scores->update(this->id, new_score);
}

int main() {
    ScoreRecord scores = ScoreRecord::open(String::from("scores.txt"));

    Rc<RefCell<ScoreRecord>> rc1 = Rc<RefCell<ScoreRecord>>::new(RefCell<ScoreRecord>::new(scores));
    Rc<RefCell<ScoreRecord>> rc2 = rc1.clone()；
    Student student1 = { .id = 1, .scores = rc1 };
    Student student2 = { .id = 2, .scores = rc2 };

    student1.update_score(String::from("100"));
    student2.update_score(String::from("99"));

    print("学生1的成绩为：" + student1.get_score());
    print("学生2的成绩为：" + student2.get_score());

    return 0;
}
```

#### 6.3.6. `Weak<T>` 解决循环引用问题

尽管 BSC 有着完善的内存安全保障机制，但是不代表不会产生内存泄漏。一个典型的例子就是同时使用 `Rc<T>` 和  `RefCell<T>` 创建循环引用，由于引用计数无法被归零，因此 `Rc<T>` 指向的数据也就不会被释放清理。

##### 6.3.6.1. 制造循环引用

```C
#include "rc.hbs"
#include "cell.hbs"

_Owned struct B;

_Owned struct A {
_Public:
    int value;
    RefCell<Rc<B>> c;
    ~A(A this) {
        printf("A is destructed, value = %d\n", this.value);
    }
};

_Owned struct B {
_Public:
    int value;
    RefCell<Rc<A>> d;
    ~B(B this) {
        printf("B is destructed, value = %d\n", this.value);
    }
};

int main() {
    A a = { .value = 5 };
    Rc<A> ap = Rc<A>::new(a);      //ap 拥有 a

    B b = { .value = 10 };
    RefMut<Rc<A>> rm_b = b.d.borrow_mut();
    *(rm_b.deref()) = ap.clone();  //通过 ap 的克隆，此处 b.d 拥有了 a
    Rc<B> bp = Rc<B>::new(b);      //bp 拥有 b

    RefMut<Rc<B>> rm_a = ap.deref()->c.borrow_mut();
    *(rm_a.deref()) = bp.clone();  //通过 bp 的克隆，此处 a.c 拥有了 b

    printf("ref count of a : %d\n", ap.strong_ref_count());
    printf("ref count of b : %d\n", bp.strong_ref_count());

    return 0;
}
```
这段代码会打印出：
```
ref count of a : 2
ref count of b : 2
```
在函数结束前，a 和 b 的引用计数都为 2，其中 a 为 ap 和 b.d 所共有，b 为 bp 和 a.c 所共有。

在函数结束处：
1. 对 a 来说，ap 走出作用域后 a 的引用计数由 2 变为 1，只有当 b.d 析构会使 a 的引用计数减为 0 从而触发 a 的析构
2. 对 b 来说，bp 走出作用域后 b 的引用计数由 2 变为 1，只有当 a.c 析构会使 b 的引用计数减为 0 从而触发 b 的析构

a 的析构需要 b 先被析构，而 b 的析构需要 a 先被析构，结果就是 a 和 b 都没有被析构，内存泄漏了！

##### 6.3.6.2. 使用 `Weak<T>` 解决循环引用

为解决这一问题，BSC 引入 `Weak<T>` 类型，与 Rc 持有所有权不同，Weak 不持有所有权，它仅仅保存一份指向数据的弱引用，**建立弱引用不会增加引用计数，它也无法阻止所引用的数据被清理掉**。

`Weak<T>` 的使用方法是：
1. 调用 new 方法，通过一个已有的 `Rc<T>` 创建 `Weak<T>`
2. 无法通过 `Weak<T>` 直接访问被引用数据，如果想要访问数据，需要将 Weak 升级为 Rc，这通过 Weak 的 upgrade 方法实现，该方法返回一个类型为 `Option<Rc<T>>` 的值，如果被引用数据已经被清理释放，则 Option 的值是 None，也就是说，Weak 本身不对被引用数据的存在性做任何担保。

##### 6.3.6.3. 循环引用场景1

我们以上一小节中 a 和 b 循环引用导致内存泄漏的例子来学习`Weak<T>`的使用：
```C
#include "rc.hbs"
#include "cell.hbs"

_Owned struct B;

_Owned struct A {
_Public:
    int value;
    RefCell<Rc<B>> c;     //A 通过 Rc 引用 B
    ~A(A this) {
        printf("A is destructed, value = %d\n", this.value);
    }
};

_Owned struct B {
_Public:
    int value;
    RefCell<Weak<A>> d;  //B 通过 Weak 引用 A
    ~B(B this) {
        printf("B is destructed, value = %d\n", this.value);
    }
};

int main() {
    A a = { .value = 5 };
    Rc<A> ap = Rc<A>::new(a);           //ap 拥有 a

    B b = { .value = 10 };
    RefMut<Weak<A>> rm_b = b.d.borrow_mut();
    *(rm_b.deref()) = Weak<A>::new(ap); //通过 ap 创建弱引用，此处 b.d 弱引用 a
    Rc<B> bp = Rc<B>::new(b);           //bp 拥有 b

    RefMut<Rc<B>> rm_a = ap.deref()->c.borrow_mut();
    *(rm_a.deref()) = bp.clone();       //通过 bp 的克隆，此处 a.c 拥有了 b

    printf("ref count of a : %d\n", ap.strong_ref_count());
    printf("ref count of b : %d\n", bp.strong_ref_count());

    return 0;
}
```
这段代码会打印出：
```
ref count of a : 1
ref count of b : 2
B is destructed, value = 10
A is destructed, value = 5
```
通过打印结果，我们看到 a 和 b 都被析构了，分析这段代码：
1. 在函数结束前，a 为 ap 所拥有，引用计数为 1，b 为 bp 和 a.c 所共有，引用计数为 2；
2. 在函数结束处，ap 走出作用域后 a 的引用计数由 1 变为 0，从而触发 a 的析构，因为 a.c 拥有 b，随着 a 的析构，b 的引用计数由 2 减为 1；随后 bp 走出作用域后 b 的引用计数由 1 变为 0，从而触发 b 的析构。

##### 6.3.6.4. 循环引用场景2

Weak 常常被应用于父子循环引用关系中，做法是：让父节点通过 Rc 来引用子节点，然后让子节点通过 Weak 来引用父节点。接下来我们构造一个简单的 tree，它有 1 个 root 节点和 2 个 leaf 节点：
```C
_Owned struct Node {
_Public:
    int value;
    RefCell<Weak<Node>> parent;      //子结点通过 Weak 引用父节点
    RefCell<Vec<Rc<Node>>> children; //父结点通过 Rc 引用子节点
	
    ~Node(Node this) {
        printf("node %d is destructed\n", this.value);
    }
};

void tree() {
    // 构造叶子节点
    Node temp_leaf1 = { .value = 5, .children = RefCell<Vec<Rc<Node>>>::new(Vec<Rc<Node>>::new()) };
    Node temp_leaf2 = { .value = 6, .children = RefCell<Vec<Rc<Node>>>::new(Vec<Rc<Node>>::new()) };
    Rc<Node> leaf1 = Rc<Node>::new(temp_leaf1);
    Rc<Node> leaf2 = Rc<Node>::new(temp_leaf2);

    printf("ref count of leaf1 after init : %d\n", leaf1.strong_ref_count());
    printf("ref count of leaf2 after init : %d\n", leaf2.strong_ref_count());

    // 构造父节点，并让父结点通过 Rc 引用子节点
    Node temp_root = { .value = 10, .children = RefCell<Vec<Rc<Node>>>::new(Vec<Rc<Node>>::new()) };
    RefMut<Vec<Rc<Node>>> rm_root_children = temp_root.children.borrow_mut();
    rm_root_children.deref()->push(leaf1.clone());
    rm_root_children.deref()->push(leaf2.clone());
    Rc<Node> root = Rc<Node>::new(temp_root);

    printf("ref count of root after init : %d\n", root.strong_ref_count());
    printf("ref count of leaf1 after root points to it : %d\n", leaf1.strong_ref_count());
    printf("ref count of leaf2 after root points to it : %d\n", leaf2.strong_ref_count());

    // 子结点通过 Weak 引用父节点
    RefMut<Weak<Node>> rm_leaf1_parent = leaf1.deref()->parent.borrow_mut();
    *(rm_leaf1_parent.deref()) = Weak<Node>::new(&_Const root);
    RefMut<Weak<Node>> rm_leaf2_parent = leaf2.deref()->parent.borrow_mut();
    *(rm_leaf2_parent.deref()) = Weak<Node>::new(&_Const root);

    printf("ref count of root after leaf1 and leaf2 weakly points to it : %d\n", root.strong_ref_count());
}
```
这段代码会打印出：
```
ref count of leaf1 after init : 1
ref count of leaf2 after init : 1
ref count of root after init : 1
ref count of leaf1 after root points to it : 2
ref count of leaf2 after root points to it : 2
ref count of root after leaf1 and leaf2 weakly points to it : 1
node 5 is destructed
node 6 is destructed
node 10 is destructed
```
通过打印结果可以看到所有的节点数据都被清理释放。

#### 6.3.7. 相关 API

##### 6.3.7.1. `Rc<T>` 对外接口

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe Rc<T> Rc<T>::new(T data)`|构造一个 Rc，开辟堆内存存储 data|`Rc<int> rc = Rc<int>::new(5);`|
|`_Safe Rc<T> Rc<T>::clone(const This * _Borrow this)`|通过一个已有 Rc，克隆出另一个 Rc，会使引用计数加 1|`Rc<int> rc2 = rc.clone();`|
|`_Safe unsigned Rc<T>::strong_ref_count(const This * _Borrow this)`|获取强引用计数|`unsigned count = rc.strong_ref_count();`|
|`_Safe unsigned Rc<T>::weak_ref_count(const This * _Borrow this)`|获取弱引用计数|`unsigned count = rc.weak_ref_count();`|
|`_Safe const T * _Borrow Rc<T>::deref(const This * _Borrow this)`|获取 Rc 指向数据的不可变借用|`const int * _Borrow data = rc.deref();`|

##### 6.3.7.2. `Weak<T>` 对外接口

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe Weak<T> Weak<T>::new(const Rc<T> * _Borrow rc)`|通过一个已有 Rc，构造出一个 Weak|`Weak<int> w = Weak<int>::new(&_Const rc);`|
|`_Safe Weak<T> Weak<T>::clone(const This * _Borrow this)`|通过一个已有 Weak，克隆出另一个 Weak|`Weak<int> w2 = w.clone();`|
|`_Safe unsigned Weak<T>::strong_ref_count(const This * _Borrow this)`|获取强引用计数|`unsigned count = w.strong_ref_count();`|
|`_Safe unsigned Weak<T>::weak_ref_count(const This * _Borrow this)`|获取弱引用计数|`unsigned count = w.weak_ref_count();`|
|`_Safe Option<Rc<T>> Weak<T>::upgrade(const This * _Borrow this)`|将 Weak 转化为对应的 Rc，转化失败时返回 None|`Option<Rc<T>> rc = w.upgrade();`|

##### 6.3.7.3. `Cell<T>` 对外接口

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe Cell<T> Cell<T>::new(T value)`|用所给 value 构造 Cell|`Cell<int> c = Cell<int>::new(5);`|
|`_Safe T Cell<T>::get(const This * _Borrow this)`|获得 Cell 内部值的拷贝|`int a = c.get();`|
|`_Safe void Cell<T>::set(const This * _Borrow this, T val)`|将 Cell 内部值替换为 val|`c.set(10);`|

##### 6.3.7.4. `RefCell<T>` 对外接口

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe RefCell<T> RefCell<T>::new(T value)`|用所给 value 构造 RefCell|`RefCell<int> c = RefCell<int>::new(5);`|
|`_Safe RefImmut<T> RefCell<T>::borrow_immut(const This * _Borrow this)`|获得 RefCell 内部值的RefImmut<T>，失败会导致 abort|`RefImmut<int> ref = c.borrow_immut();`|
|`_Safe Option<RefImmut<T>> RefCell<T>::try_borrow_immut(const This * _Borrow this)`|获得 RefCell 内部值的 RefImmut<T>，失败会返回 None|`Option<RefImmut<int>> ref = c.try_borrow_immut();`|
|`_Safe RefMut<T> RefCell<T>::borrow_mut(const This * _Borrow this)`|获得 RefCell 内部值的 RefMut<T>，失败会导致 abort|`RefMut<int> ref = c.borrow_mut();`|
|`_Safe Option<RefMut<T>> RefCell<T>::try_borrow_mut(const This * _Borrow this)`|获得 RefCell 内部值的 RefMut<T>，失败会返回 None|`Option<RefMut<int>> ref = c.try_borrow_mut();`|

##### 6.3.7.5. `RefImmut<T>/RefMut<T>` 对外接口

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe const T * _Borrow RefImmut<T>::deref(const This * _Borrow this)`|获取 RefCell 内部值的不可变借用|`const int * _Borrow p = immut_ref.deref();`|
|`_Safe T * _Borrow RefMut<T>::deref(This * _Borrow this)`|获取 RefCell 内部值的可变借用|`int * _Borrow p = mut_ref.deref();`|

### 6.4. 协程调度器

#### 6.4.1. Scheduler

##### 6.4.1.1. 概述

`Scheduler` 是 BiShengC 语言提供的负责协调和管理协程的数据结构，它使用了协程机制来支持高并发的异步编程，主要作用是将可执行的任务分配给可用线程来执行，以最大程度地利用计算机资源。其使用示例如下：

```c
#include <unistd.h>
#include "scheduler.hbs" // 引入头文件

atomic_int g_student_num = 10;

struct Student {
    char * name;
    int age;
    int score;
};

struct Student nameList[] =
{
    {"Mary", 12, 90},
    {"John", 13, 95},
    {"Michael", 12, 93},
    {"Emily", 11, 92},
    {"James", 12, 86},
    {"Emma", 12, 95},
    {"William", 11, 90},
    {"Jessica", 13, 80},
    {"Lily", 12, 92},
    {"Sarah", 12, 88}
};

_Async void readName(int i) {
    // 模拟 IO 操作，读取学生名单
    printf("name: %s, age: %d, score: %d\n", nameList[i].name, nameList[i].age, nameList[i].score);

    atomic_fetch_sub(&g_student_num, 1);
    // 任务完成，销毁调度器
    if (atomic_load(&g_student_num) == 0) {
        struct Scheduler::destroy();
    }
}

int main() {
    // 初始化，创建 4 个线程
    struct Scheduler::init(4);
    for (int i = 0; i < g_student_num; i++) {
        // 将任务放入执行队列中
        struct Scheduler::spawn(readName(i));
    }
    // 执行调度器
    struct Scheduler::run();
    return 0;
}
```

输出结果如下：

```
name: Mary, age: 12, score: 90
name: Michael, age: 12, score: 93
name: Emily, age: 11, score: 92
name: James, age: 12, score: 86
name: Emma, age: 12, score: 95
name: William, age: 11, score: 90
name: Jessica, age: 13, score: 80
name: Lily, age: 12, score: 92
name: Sarah, age: 12, score: 88
name: John, age: 13, score: 95
```

调度器是一个用于管理和调度任务的工具，`init`方法是在创建调度器对象时调用的，主要用于初始化调度器的一些属性。`spawn` 方法用于创建一个异步任务，并将任务添加到任务队列中**等待执行**。`run` 方法是调度器的核心方法，用于**执行异步任务**。需要注意的一点是，只有当我们调用 `run` 方法时，调度器才会真正的执行任务。`destroy` 方法是在我们不再需要使用调度器时调用的，主要用于清理调度器的一些资源和释放占用的系统资源。

另外，从这个输出结果来看，输出顺序并不是按照数组本身的顺序，并且多次执行输出顺序也可能不同，所以这比较适用于不需要严格要求执行顺序的任务。

##### 6.4.1.2. 头文件

```c
#include "scheduler.hbs"
```

##### 6.4.1.3. API

| 对外接口                                                     | 接口功能                                                     | 代码示例                                                     |
| ------------------------------------------------------------ | ------------------------------------------------------------ | ------------------------------------------------------------ |
| `void struct Scheduler::init(unsigned int threadCount)`      | 用于初始化调度器，不可多次重复初始化，参数为用户需要创建的线程数 | struct Scheduler::init(4);                                   |
| `struct Task * struct Scheduler::spawn(_Trait Future<struct Void> * future)` | 创建异步任务，并将任务放入执行队列中等待执行（目前仅接受返回类型是void的任务）。 | _Async void  taskFunc(int i) { <br/>    while(i < 10000) { <br/>        i = (i * 2) + 3 ; <br/>    }<br/>    printf("result: %d\n", i);<br/>}<br>struct Scheduler::spawn(taskFunc(0)); |
| `void struct Scheduler::run()`                               | 执行通过 spawn 函数创建的异步任务                            | struct Scheduler::run();                                     |
| `void struct Scheduler::destroy()`                           | 销毁调度器，释放资源                                         | struct Scheduler::destroy();                                 |

具体数据结构介绍如下：

`struct Scheduler`：表示调度器，包括任务队列和线程池。通过 `struct Scheduler::init`方法创建并初始，但由于一个进程只能有一个 Scheduler，所以不能重复初始化。当然，也不允许未初始化就直接使用，在调用 `struct Scheduler::spawn` 或  `struct Scheduler::run` 方法前，必须调 `struct Scheduler::init`。如果不再需要调度器了，可以通过 `struct Scheduler::destroy` 方法进行销毁（如果不销毁，进程无法终止）。

`strcut Task`: 表示异步任务，包括任务的状态和执行上下文。通过 `struct Scheduler::spawn` 方法进行创建，创建完成后会将其放入执行队列，但不会立马执行。只有调用了 `struct Scheduler::run` 方法才会真正的执行队列中的任务。

另外，我们注意到 `struct Scheduler::spawn` 方法的入参是 `_Trait Future<struct Void> *` 类型（`_Trait Future` 的定义可参考无栈协程章节），所以我们除了可以传入返回类型是 `void` 的 _Async 函数调用，也可以传显式返回 `_Trait Futrue<struct Void> *`  类型的函数调用，具体使用如下：

```c
#include "scheduler.hbs"

atomic_int g_task_num = 10;

struct _Futurework {
    int a;
    int __future_state;
};

// 必须实现 poll 和 free 两个函数
struct PollResult<struct Void> struct _Futurework::poll(struct _Futurework *this) {
    switch (this->__future_state) {
      case 0:
        goto __L0;
    }
  __L0:
    ;
    printf("The %d-th calculation begins\n", this->a);
    while (this->a < 100000000)
        {
            this->a++;
        }

    atomic_fetch_sub(&g_task_num, 1);
    if (atomic_load(&g_task_num) == 0) {
        struct Scheduler::destroy();
    }

    this->__future_state = -1;
    struct Void __RES_RETURN = (struct Void){};
    return struct PollResult<struct Void>::completed(__RES_RETURN);
}

void struct _Futurework::free(struct _Futurework *this) {
    if (this != 0) {
        free((void *)this);
        this = (struct _Futurework *)(void *)0;
    }
}

_Impl _Trait Future<struct Void> for struct _Futurework;

_Trait Future<struct Void>* work(int a)     {
  struct _Futurework* ptr = malloc(sizeof(struct _Futurework));
  ptr->a = a;
  ptr->__future_state = 0;
  return ptr;
}

int main() {
    struct Scheduler::init(4);
    for (int i = 0; i < 10; i++) {
        struct Scheduler::spawn(work(i));
    }
    struct Scheduler::run();
    return 0;
}
```

### 6.5. 网络库

#### 6.5.1. Ipv4Addr

`Ipv4Addr`是 BiShengC 语言提供的表示 IPv4 地址的数据结构，其使用示例如下：

```c
void test() {
    struct Ipv4Addr ip = struct Ipv4Addr::new(192, 168, 0, 1);
    uint32_t bits = ip.to_bits();
    assert(bits == 0xc0a80001);
}
```

`Ipv4Addr`提供的对外接口及相应的使用用例如下：

|对外接口|接口功能|代码示例|
|---|---|---|
|`_Safe struct Ipv4Addr struct Ipv4Addr::new(uint8_t a, uint8_t b, uint8_t c, uint8_t d)`|创建 Ipv4Addr 实例|struct Ipv4Addr ip = struct Ipv4Addr::new(192, 168, 0, 1);|
|`_Safe uint32_t struct Ipv4Addr::to_bits(This this)`|将 Ipv4Addr 实例转换成 uint32_t 类型|uint32_t bits = ip.to_bits();|

## 附录

### 附录A. 关键字

下面的列表包含了毕昇C语言新增的关键字及其功能描述。

- `_Trait`: 用于定义一个`_Trait`
- `_Impl`: 用于为一个类型实现一个或多个`_Trait`
- `This`: 用于在成员函数中表示当前类型
- `this`: 用于在实例成员函数中表示当前实例或指向当前实例的指针
- `constexpr`: 用于定义编译时常量表达式或在编译时求值的函数
- `_Safe`: 用于声明安全区
- `_Unsafe`: 用于声明非安全区
- `_Owned`: 用于修饰拥有所有权的指针类型或`_Owned struct`
- `_Borrow`: 用于修饰借用指针类型
- `_Take`: 用于修饰指针形参，支持通过指针转移所指对象中的所有权
- `_ArrayElem`: 用于修饰指向数组的带所有权的指针或指向数组元素的借用指针
- `_Const`: 用于获取不可变借用
- `_Mut`: 用于获取可变借用
- `_Private`: 用于修饰`_Owned struct`的私有成员
- `_Public`: 用于修饰`_Owned struct`的公共成员
- `_Nonnull`: 用于修饰非空指针类型
- `_Nullable`: 用于修饰可空指针类型
- `nullptr`: 用于表示空指针的字面量
- `_Async`: 用于修饰异步函数
- `_Await`: 用于异步函数调用

### 附录B. 语法

本章对毕昇 C 语言的语法使用 EBNF（Extended Backus-Naur Form，扩展巴科斯范式）进行规范化描述。由于毕昇 C 语言扩展自 C 语言，本节不再列出 C 语言已有的语法的 EBNF 表示，**仅给出毕昇 C 语言扩展的语法的 EBNF 表示**，关于 C 语言已有语法的 EBNF 表示可查阅[ C11 标准规范](https://www.iso-9899.info/n1570.html#A.)。本章的组织结构与 C11 标准规范的附录 A 保持一致，用户可将两者对比阅读，能够清晰直观地了解到毕昇 C 扩展的 EBNF 表示的内容。

在本章中使用的语法符号中，采用与 C11 标准规范中类似的表示方式：

- 使用前下划线（_）加小写字母表示语法类别（即非终结符），前下划线加大写字母或没有前下划线则表示字面量和字符集合（即终结符）；
- 在代码块的第一行，非终结符后接冒号（:）表示非终结符的具体定义（即产生式规则）；
- 除了以“one of”开头外，其他的可选定义都列在不同的行中，可选的非终结符使用后缀“_opt”表示；
- 对于向 C11 已有的语法类别中新增语法，使用“....”表示省略已有的语法规则。


#### B.1. Lexical grammar

##### B.1.1. Lexical elements

无新增或修改。

##### B.1.2. Keywords

`_keyword`的产生式规则有如下变化：

1. 新增 20 个关键字，为`_keyword`新增 20 条产生式：

```text
_keyword : one of
    ....         _Impl         This
    _Async       nullptr       this
    _Await       _Owned        _Trait
    _Borrow      _Private      _Unsafe
    constexpr    _Public       _Nonnull
    _Safe        _Nullable     _Const
    _Mut         _ArrayElem    _Take
```

##### B.1.3. Identifiers

无新增或修改。

##### B.1.4. Universal character names

无新增或修改。

##### B.1.5. Constants

无新增或修改。

##### B.1.6. String literals

无新增或修改。

##### B.1.7. Punctuators

`_punctuator`的产生式规则有如下变化：

1. 新增 6 个运算符和分隔符，为`_punctuator`新增 6 条产生式。

```text
_punctuator : one of
    ....          ::
    &_Const       &_Mut
    &_Const *     &_Mut *
    &_Take
```

##### B.1.8. Header names

无新增或修改。

##### B.1.9. Preprocessing numbers

无新增或修改。

##### B.1.10. Pointer literals

新增`_pointer-literal`，表示空指针字面量：

```text
_pointer-literal :
    nullptr
```


#### B.2. Phrase structure grammar

##### B.2.1. Expressions

`_primary-expression`的产生式规则有如下变化：

1. 支持泛型特性，修改了`_primary-expression`的第 1 条产生式；
2. `this`属于`_primary-expression`，为`_primary-expression`新增 1 条产生式。

```text
_primary-expression :
    ....
    _identifier _template-declaration_opt
    this
```

`_postfix-expression`的产生式规则有如下变化：

1. 支持泛型函数，修改了`_postfix-expression`的第 4 和第 5 条产生式；
2. 允许调用静态成员函数和实例成员函数，为`_postfix-expression`新增 2 条产生式。

```text
_postfix-expression :
    ....
    _postfix-expression . _identifier _template-declaration_opt
    _postfix-expression -> _identifier _template-declaration_opt
    _nested-name-specifier
    _postfix-expression _identifier _template-declaration_opt
```

`_unary-expression`的产生式规则有如下变化：

1. 允许使用`_Await`关键字修饰表达式，为`_unary-expression`新增 1 条产生式。

```text
_unary-expression :
    ....
    _Await _unary-expression
```

`_unary-operator`的产生式规则有如下变化：

1. 新增 5 种一元运算符，为`_unary-operator`新增 5 条产生式。

```text
_unary-operator : one of
    ....         &_Const *     &_Mut
    &_Const       &_Mut *
    &_Take
```

##### B.2.2. Declarations

新增`_template-parameter`，表示泛型形参：

```text
_template-parameter :
    _identifier
    _parameter-declaration
```

新增`_template-parameter-list`，表示泛型形参列表：

```text
_template-parameter-list :
    _template-parameter
    _template-parameter-list , _template-parameter
```

新增`_template-argument`，表示泛型实参：

```text
_template-argument :
    _constant-expression
    _type-name
```

新增`_template-argument-list`，表示泛型实参列表：

```text
_template-argument-list :
    _template-argument
    _template-argument-list , _template-argument
```

新增`_template-declaration`，表示泛型形参声明或泛型实参声明：

```text
_template-declaration :
    < _template-parameter-list >
    < _template-argument-list >
```

新增`_constexpr-specifier`，表示常量表达式限定符：

```text
_constexpr-specifier :
    constexpr
```

`_declaration-specifiers`的产生式规则有如下变化：

1. `_constexpr-specifier`可修饰声明，为`_declaration-specifiers`新增 1 条产生式。

```text
_declaration-specifiers :
    ....
    _constexpr-specifier _declaration-specifiers_opt
```

`_initializer`的产生式规则有如下变化：

1. 支持通过`typedef`和等号定义类型别名的新语法，为`_initializer`新增 1 条产生式。

```text
_initializer :
    ....
    _type-name
```

`_type-specifier`的产生式规则有如下变化：

1. 新增 2 种类型限定符，为`_type-specifier`新增 2 条产生式。

```text
_type-specifier :
    ....
    This
    _trait-name
```

`_struct-or-union-specifier`的产生式规则有如下变化：

1. 允许定义泛型结构体和联合体，修改了`_struct-or-union-specifier`的第 1 和第 2 条产生式。

```text
_struct-or-union-specifier :
    _struct-or-union _identifier_opt _template-declaration_opt { _struct-declaration-list }
    _struct-or-union _identifier _template-declaration_opt
```

`_type-qualifier`的产生式规则有如下变化：

1. 新增 6 种类型限定符，为`_type-qualifier`新增 6 条产生式。

```text
_type-qualifier :
    ....
    _Borrow
    _Owned
    _ArrayElem
    _Nonnull
    _Nullable
    _Take
```

新增`_safe-specifier`，表示安全限定符：

```text
_safe-specifier :
    _Safe
    _Unsafe
```

新增`_access-specifier`，表示访问限定符：

```text
_access-specifier :
    _Public
    _Private
```

`_function-specifier`的产生式规则有如下变化：

1. 新增 3 种函数限定符，为`_function-specifier`新增 2 条产生式。

```text
_function-specifier :
    ....
    _Async
    _safe-specifier
```

新增`_nested-name-specifier`，表示嵌套限定符：

```text
_nested-name-specifier :
    _type-name ::
```

`_direct-declarator`的产生式规则有如下变化：

1. 支持泛型函数定义，修改了`_direct-declarator`的第 1 条产生式；
2. 支持为类型声明和定义扩展成员函数，为`_direct-declarator`新增 2 条产生式。

```text
_direct-declarator :
    ....
    _identifier _template-declaration_opt
    _nested-name-specifier
    _direct-declarator _identifier _template-declaration_opt ( _parameter-type-list )
```

`_typedef-name`的产生式规则有如下变化：

1. 支持对泛型类型定义别名，修改了`_typedef-name`的第 1 条产生式。

```text
_typedef-name :
    _identifier _template-declaration_opt
```

##### B.2.3. Statements

`_compound-statement`的产生式规则有如下变化：

1. 安全限定符可修饰代码块，修改了`_compound-statement`的第 1 条产生式。

```text
_compound-statement :
    _safe-specifier_opt { _block-item-list_opt }
```

`_selection-statement`的产生式规则有如下变化：

1. 常量表达式限定符可修饰`if`语句的条件表达式，修改了`_selection-statement`的第 1 和 第 2 条产生式。

```text
_selection-statement :
    if _constexpr-specifier_opt ( _expression ) _statement
    if _constexpr-specifier_opt ( _expression ) _statement else _statement
```

##### B.2.4. External definitions

新增`_function-declaration`，表示函数声明：

```text
_function-declaration :
    _declaration-specifiers _pointer_opt _identifier ( _parameter-type-list ) ;
```

新增`_function-declaration-list`，表示函数声明列表：

```text
_function-declaration-list :
    _function-declaration
    _function-declaration-list _function-declaration
```

新增`_trait-name`的定义，表示`_Trait`的名称：

```text
_trait-name :
    _Trait _identifier _template-declaration_opt
```

新增`_trait-definition`，表示`_Trait`的定义：

```text
_trait-definition :
    _trait-name { _function-declaration-list } ;
```

新增`_impl-declaration`，表示实现`_Trait`：

```text
_impl-declaration :
    _Impl _trait-name for _type-name ;
```

新增`_dtor-definition`，表示析构函数定义：

```text
_dtor-definition :
    ~ _identifier ( _declaration ) _compound-statement
```

新增`_member-declaration`，表示`_Owned struct`成员种类：

```text
_member-declaration :
    _declaration
    _dtor-definition
    _function-definition
```

新增`_member-specification`，表示`_Owned struct`成员变量或成员函数：

```text
_member-specification :
    _member-declaration _member-specification_opt
    _access-specifier : _member-specification_opt
```

新增`_owned-struct-declaration`，表示`_Owned struct`类型声明：

```text
_owned-struct-declaration :
    _Owned struct _identifier _template-declaration_opt { _member-specification_opt } ;
```

`_external-declaration`的产生式规则有如下变化：

1. `_Trait`定义、实现`_Trait`和`_Owned struct`类型声明都属于外部声明，为`_external-declaration`新增 3 条产生式。

```text
_external-declaration :
    ....
    _trait-definition
    _impl-declaration
    _owned-struct-declaration
```


#### B.3. Preprocessing directives

无新增或修改。

### 附录C. GNU C扩展

下面的列表包含了毕昇C语言支持的GNU C扩展。

- [Referring to a Type with typeof](https://gcc.gnu.org/onlinedocs/gcc/Typeof.html)
- [Conditionals with Omitted Operands](https://gcc.gnu.org/onlinedocs/gcc/Conditionals.html)
- [Statements and Declarations in Expressions](https://gcc.gnu.org/onlinedocs/gcc/Statement-Exprs.html)

### 附录D. 安全区可调用的内置函数

安全区禁止调用非 `_Safe` 函数。对于不涉及内存访问、不会分配或释放内存、也不会构造或暴露地址的编译器内置函数，毕昇C编译器维护了一份白名单，白名单中的内置函数可以在安全区内直接调用。

白名单只解除“被调用函数必须是 `_Safe` 函数”这一限制，内置函数的实参和返回值仍须符合安全区的其他规则。内置函数的使用者仍需保证其前置条件成立，例如 `__builtin_clz`、`__builtin_ctz` 的参数不能为 0，否则仍可能触发未定义行为。

当前实现的白名单按类别说明如下。

#### D.1. 分支与优化提示

- `__builtin_expect`：提示编译器某个表达式的期望取值。
- `__builtin_expect_with_probability`：带概率地提示编译器某个表达式的期望取值。
- `__builtin_unpredictable`：提示编译器该分支或表达式的取值不可预测。

#### D.2. 整数运算与位操作

- `__builtin_abs`、`__builtin_labs`、`__builtin_llabs`：求整数绝对值。
- `__builtin_bswap16`、`__builtin_bswap32`、`__builtin_bswap64`：按字节反转整数。
- `__builtin_bitreverse8`、`__builtin_bitreverse16`、`__builtin_bitreverse32`、`__builtin_bitreverse64`：按位反转整数。
- `__builtin_rotateleft8`、`__builtin_rotateleft16`、`__builtin_rotateleft32`、`__builtin_rotateleft64`：向左循环移位。
- `__builtin_rotateright8`、`__builtin_rotateright16`、`__builtin_rotateright32`、`__builtin_rotateright64`：向右循环移位。
- `__builtin_clzs`、`__builtin_clz`、`__builtin_clzl`、`__builtin_clzll`：计算前导零的个数。
- `__builtin_ctzs`、`__builtin_ctz`、`__builtin_ctzl`、`__builtin_ctzll`：计算尾随零的个数。
- `__builtin_ffs`、`__builtin_ffsl`、`__builtin_ffsll`：查找最低位 1 的位置。
- `__builtin_parity`、`__builtin_parityl`、`__builtin_parityll`：计算二进制表示中 1 的个数的奇偶性。
- `__builtin_popcount`、`__builtin_popcountl`、`__builtin_popcountll`：统计二进制表示中 1 的个数。
- `__builtin_clrsb`、`__builtin_clrsbl`、`__builtin_clrsbll`：计算前导符号位的个数。

#### D.3. 浮点分类与比较

- `__builtin_isnan`、`__builtin_isinf`、`__builtin_isinf_sign`、`__builtin_isfinite`、`__builtin_isnormal`：对浮点值进行分类判断。
- `__builtin_signbit`、`__builtin_signbitf`、`__builtin_signbitl`：判断浮点值的符号位。
- `__builtin_fpclassify`：按调用方给出的分类值对浮点值进行分类。
- `__builtin_isgreater`、`__builtin_isgreaterequal`、`__builtin_isless`、`__builtin_islessequal`、`__builtin_islessgreater`、`__builtin_isunordered`：对浮点值进行比较，并正确处理 NaN。

#### D.4. 浮点常量

- `__builtin_huge_val`、`__builtin_huge_valf`、`__builtin_huge_vall`、`__builtin_huge_valf16`、`__builtin_huge_valf128`：生成相应浮点类型的无穷大常量。
- `__builtin_inf`、`__builtin_inff`、`__builtin_infl`、`__builtin_inff16`、`__builtin_inff128`：生成相应浮点类型的无穷大值。

#### D.5. 浮点规范化

- `__builtin_canonicalize`、`__builtin_canonicalizef`、`__builtin_canonicalizef16`、`__builtin_canonicalizel`：将浮点值转换为相应的规范形式。

#### D.6. 纯数学函数

以下函数在正常浮点输入下不会设置 `errno`，也不会触发浮点异常；它们可能由编译器降级为外部 libm 调用。

- `__builtin_fabs`、`__builtin_fabsf`、`__builtin_fabsl`、`__builtin_fabsf16`、`__builtin_fabsf128`：求浮点值的绝对值。
- `__builtin_copysign`、`__builtin_copysignf`、`__builtin_copysignf16`、`__builtin_copysignl`、`__builtin_copysignf128`：将第二个参数的符号复制到第一个参数。
- `__builtin_fmin`、`__builtin_fminf`、`__builtin_fminf16`、`__builtin_fminl`、`__builtin_fminf128`：求两个浮点值中的较小值。
- `__builtin_fmax`、`__builtin_fmaxf`、`__builtin_fmaxf16`、`__builtin_fmaxl`、`__builtin_fmaxf128`：求两个浮点值中的较大值。
- `__builtin_nearbyint`、`__builtin_nearbyintf`、`__builtin_nearbyintl`、`__builtin_nearbyintf128`：按当前舍入方向取整，且不触发 inexact 异常。

可能触发 `FE_INEXACT` 的 `__builtin_ceil`、`__builtin_floor`、`__builtin_trunc`、`__builtin_round`、`__builtin_rint`、`__builtin_cbrt`，以及可能设置 `errno` 或触发其他浮点异常的 `__builtin_sqrt`、`__builtin_fmod`、`__builtin_fma`、`__builtin_ldexp` 等，当前不纳入白名单。
