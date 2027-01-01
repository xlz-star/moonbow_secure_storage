# Moonbow Secure Storage

`xlz-star/moonbow_secure_storage` 用系统安全存储保存短字符串。0.7.x 和 0.6.x 需要 [Moonbow](https://github.com/xlz-star/moonbow) 0.14.x 和 CLI 0.13.0 以上，框架 0.13.x 请用 0.5.x，0.12.x 请用 0.4.x，0.11.x 请用 0.3.x，0.10.x 请用 0.2.x，0.8.x 请用 0.1.0。0.7.0 为 `Options` 新增 `persistent` 字段，与 0.6.x 不完全源码和二进制兼容：直接构造 `Options { ... }` 的代码需补字段，已有二进制需重新编译；存储格式未变，升级后能读出原来的数据。在应用根目录运行 `moon add xlz-star/moonbow_secure_storage`，在使用该插件的 `moon.pkg` 导入 `"xlz-star/moonbow_secure_storage" @storage`。创建 `@ui.App` 后打开存储。

```moonbit
let store = @storage.open(app, @storage.Options::new("com.example.reader"))
store.write("theme", "dark", result => {
  if result is Err(_) { println("保存失败") }
})
store.read("theme", result => {
  match result {
    Ok(Some(value)) => println(value)
    Ok(None) => println("尚未设置")
    Err(_) => println("读取失败")
  }
})
store.delete("theme", _ => ())
```

运行 `mb plugins`，审查并提交锁文件。用 `mb test` 运行测试，OHOS 属性构造的主机测试用 `cc -std=c11 -I. tests/ohos_attrs_test.c -o /tmp/ohos_attrs_test && /tmp/ohos_attrs_test` 运行。开发独立模块时，可将模块和框架的路径都写入本机 `moon.work`。

同一实例的请求按提交顺序在后台执行，回调在主线程交付。服务名和键各为 1 到 100 个 UTF-8 字节，不能含 NUL。请用应用标识作为服务名，键中不要放敏感信息。值可为空，最多 1024 个 UTF-8 字节。超出上限返回 `ValueTooLarge`，保留旧值。不同实例之间不保证执行顺序。`memory()` 创建隔离的内存测试存储，回调同步执行，忽略 `persistent`。

`Options::new` 的 `persistent`（默认 `false`）仅 HarmonyOS 生效：每次写入按写入实例的 `Options.persistent` 决定该资产的持久属性（`true` 时附带 `IS_PERSISTENT=true`，`false` 时不附带），覆盖写入会改写既有资产的持久属性。为 `true` 时数据写入 Asset Store Kit 的持久化存储，应用卸载后保留，恢复出厂设置或删除子用户时清除，不参与跨设备同步或克隆。应用需在 `module.json5` 声明 `ohos.permission.STORE_PERSISTENT_DATA`（normal、安装即授予）；未声明时持久化写入返回 `AccessDenied`。同一 `service` 的所有写入实例必须使用相同的 `persistent`，否则后写者会翻转既有键的持久属性；持久化数据请使用独立的 `service`，避免把会话或凭据一并持久化。其他平台忽略该开关，不报错，也不影响既有行为。

| 平台 | 后端和要求 |
|---|---|
| macOS、iOS | Keychain，默认 `AfterFirstUnlockThisDeviceOnly`。共享时传 `access_group` 并在应用签名和 entitlements 中配置同一组 |
| Android | Android Keystore 保护 AES-GCM 密钥，密文写入应用的 `noBackupFilesDir` |
| HarmonyOS NEXT | Asset Store Kit，设备首次解锁后可用。写入时 `persistent` 为 `true` 的资产卸载保留，需在应用 `module.json5` 声明 `ohos.permission.STORE_PERSISTENT_DATA`；恢复出厂设置或删除子用户时清除，不随克隆或同步迁移 |
| Windows | 当前用户的 Credential Manager，凭据保留在本机 |
| Linux | 动态加载 libsecret，依赖桌面 Secret Service，缺失时返回 `Unavailable` |

Apple 以外的平台只接受默认的 `accessibility` 和空缺的 `access_group`。本模块不做明文回退。读取时请分别处理条目缺失、存储不可用、访问被拒以及数据损坏，避免用空值覆盖尚未读出的数据。
