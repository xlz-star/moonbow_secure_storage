///|
#derive(Eq, Debug)
pub(all) enum StorageError {
  InvalidKey
  InvalidOptions
  ValueTooLarge
  Unavailable
  AccessDenied
  CorruptData
  IoError
}

///|
#derive(Eq, Debug)
pub(all) enum Accessibility {
  AfterFirstUnlockThisDeviceOnly
  WhenUnlockedThisDeviceOnly
  AfterFirstUnlock
  WhenUnlocked
}

///|
/// 存储选项。`service` 是独立命名空间，应使用应用自己的唯一标识。
/// `persistent` 仅在 HarmonyOS 生效：每次写入按写入实例的 `persistent` 决定资产的
/// 持久属性（`true` 时附带 `IS_PERSISTENT=true`，`false` 时不附带），覆盖写入会改写
/// 既有资产的该属性；为 `true` 的资产应用卸载后保留，恢复出厂设置或删除子用户时清除，
/// 不参与跨设备同步或克隆。
/// 同一 `service` 的所有写入实例必须使用相同的 `persistent`，否则后写者会翻转既有键的
/// 持久属性；持久化数据请使用独立的 `service`，避免把会话或凭据一并持久化。
/// 其他平台忽略该开关，不报错，也不影响既有行为；`memory()` 忽略该开关。
pub(all) struct Options {
  service : String
  accessibility : Accessibility
  access_group : String?
  persistent : Bool
}

///|
/// 创建存储选项。`persistent` 默认 `false`，仅 HarmonyOS 生效；每次写入按写入实例的取值
/// 决定资产持久属性，同一 `service` 的写入实例须保持一致，语义见 `Options`。
pub fn Options::new(
  service : String,
  accessibility~ : Accessibility = AfterFirstUnlockThisDeviceOnly,
  access_group? : String,
  persistent~ : Bool = false,
) -> Options {
  { service, accessibility, access_group, persistent, }
}

///|
priv struct Request {
  job : @background.Job
  callback : (Result[String?, StorageError]) -> Unit
}

///|
priv enum Backend {
  Native(@ui.App, Options, Array[Request])
  Memory(Map[String, String])
}

///|
struct SecureStorage {
  backend : Backend
}

///|
/// 打开独立命名空间。同一实例的请求顺序执行，结果在主线程交付。
/// service 应使用应用自己的唯一标识，持久化数据请使用独立的 service，同一 service 的
/// 写入实例须使用相同的 persistent。
/// access_group 和 accessibility 仅用于 Apple 平台；persistent 仅用于 HarmonyOS。
pub fn open(app : @ui.App, options : Options) -> SecureStorage {
  { backend: Native(app, options, []), }
}

///|
/// 隔离的测试存储。同步调用回调，不读写系统存储，忽略 persistent。
pub fn memory() -> SecureStorage {
  { backend: Memory(Map([])), }
}

///|
#borrow(name, group, data)
extern "C" fn new_job(
  operation : Int32,
  name : Bytes,
  group : Bytes,
  access : Int32,
  data : Bytes,
  status : Int32,
  persistent : Int32,
) -> @background.Job = "moonbow_storage_new"

///|
#borrow(job)
extern "C" fn take(job : @background.Job) -> Bytes = "moonbow_storage_take"

///|
fn decode(reply : Bytes) -> Result[String?, StorageError] {
  match reply[0] {
    0 => {
      let value = @utf8.decode(reply[1:]) catch { _ => return Err(CorruptData) }
      Ok(Some(value))
    }
    1 => Ok(None)
    2 => Err(Unavailable)
    3 => Err(AccessDenied)
    4 => Err(CorruptData)
    6 => Err(InvalidOptions)
    7 => Err(InvalidKey)
    8 => Err(ValueTooLarge)
    _ => Err(IoError)
  }
}

///|
fn submit(app : @ui.App, queue : Array[Request]) -> Unit {
  let request = queue[0]
  app.spawn_background(request.job, (job, app) => {
    (request.callback)(decode(take(job)))
    queue.remove(0) |> ignore
    if !queue.is_empty() {
      submit(app, queue)
    }
  })
  |> ignore
}

///|
fn valid_name(text : String, limit : Int32) -> Bool {
  !text.is_empty() &&
  !text.contains_char('\u0000') &&
  @utf8.encode(text).length() <= limit
}

///|
fn SecureStorage::request(
  self : SecureStorage,
  op : Int32,
  key : String,
  value : String,
  done : (Result[String?, StorageError]) -> Unit,
) -> Unit {
  let data = @utf8.encode(value)
  let invalid = if !valid_name(key, 100) {
    7
  } else if data.length() > 1024 {
    8
  } else {
    0
  }
  match self.backend {
    Memory(values) => {
      if invalid == 7 {
        return done(Err(InvalidKey))
      }
      if invalid == 8 {
        return done(Err(ValueTooLarge))
      }
      if op == 0 {
        return done(Ok(values.get(key)))
      }
      if op == 1 {
        values[key] = value
      } else {
        values.remove(key)
      }
      done(Ok(None))
    }
    Native(app, options, queue) => {
      let group = options.access_group.unwrap_or("")
      let service = options.service
      let status = if !valid_name(service, 100) ||
        (options.access_group is Some(_) && !valid_name(group, 255)) {
        6
      } else {
        invalid
      }
      let access = match options.accessibility {
        AfterFirstUnlockThisDeviceOnly => 0
        WhenUnlockedThisDeviceOnly => 1
        AfterFirstUnlock => 2
        WhenUnlocked => 3
      }
      let persistent = if options.persistent { 1 } else { 0 }
      // 长度前缀避免命名空间和键里的分隔符产生歧义。版本不占用 1024 字节的值空间。
      let name = if status == 0 {
        @utf8.encode("moonbow:v1:\{service.length()}:\{service}\{key}")
      } else {
        b""
      }
      let job = new_job(
        op,
        name,
        @utf8.encode(group),
        access,
        data,
        status,
        persistent,
      )
      queue.push({ job, callback: done, })
      if queue.length() == 1 {
        submit(app, queue)
      }
    }
  }
}

///|
/// 缺失时返回 Ok(None)，空字符串返回 Ok(Some(""))。
pub fn SecureStorage::read(
  self : SecureStorage,
  key : String,
  done : (Result[String?, StorageError]) -> Unit,
) -> Unit {
  self.request(0, key, "", done)
}

///|
/// 值按 UTF-8 计最多 1024 字节，超限不覆盖原值。
pub fn SecureStorage::write(
  self : SecureStorage,
  key : String,
  value : String,
  done : (Result[Unit, StorageError]) -> Unit,
) -> Unit {
  self.request(1, key, value, result => done(result.map(_ => ())))
}

///|
/// 删除不存在的键也成功。
pub fn SecureStorage::delete(
  self : SecureStorage,
  key : String,
  done : (Result[Unit, StorageError]) -> Unit,
) -> Unit {
  self.request(2, key, "", result => done(result.map(_ => ())))
}
