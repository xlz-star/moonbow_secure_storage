///|
test "UTF-8 上限，超长值保留原值，空值与缺失可区分" {
  let store = @moonbow_secure_storage.memory()
  let full = "中".repeat(341) + "x"
  let replies = []
  let writes = []
  store.read("key", r => replies.push(r))
  store.write("key", "", r => writes.push(r))
  store.read("key", r => replies.push(r))
  store.write("key", full, r => writes.push(r))
  store.write("key", full + "x", r => writes.push(r))
  store.read("key", r => replies.push(r))
  store.delete("key", r => writes.push(r))
  store.delete("key", r => writes.push(r))
  assert_true(writes is [Ok(_), Ok(_), Err(ValueTooLarge), Ok(_), Ok(_)])
  store.read("key", r => replies.push(r))
  assert_true(
    replies is [Ok(None), Ok(Some("")), Ok(Some(s)), Ok(None)] && s == full,
  )
}

///|
test "实例隔离，非法键不影响相邻键" {
  let first = @moonbow_secure_storage.memory()
  let second = @moonbow_secure_storage.memory()
  let results = []
  first.write("a", "one", _ => ())
  second.read("a", r => results.push(r))
  first.read("a\u0000b", r => results.push(r))
  first.read("", r => results.push(r))
  first.read("a", r => results.push(r))
  assert_true(
    results is [Ok(None), Err(InvalidKey), Err(InvalidKey), Ok(Some("one"))],
  )
}

///|
test "Options persistent 默认 false，显式开启，memory 忽略持久化" {
  let defaults = @moonbow_secure_storage.Options::new("com.example.reader")
  assert_true(!defaults.persistent)
  assert_true(defaults.accessibility is AfterFirstUnlockThisDeviceOnly)
  assert_true(defaults.access_group is None)
  let persistent = @moonbow_secure_storage.Options::new(
    "com.example.reader",
    persistent=true,
  )
  assert_true(persistent.persistent)
  let store = @moonbow_secure_storage.memory()
  let results = []
  store.write("key", "value", _ => ())
  store.read("key", r => results.push(r))
  assert_true(results is [Ok(Some("value"))])
}

///|
test "原生请求失败也按队列交付，回调中可继续排队" {
  let app = @ui.App::new()
  let store = @moonbow_secure_storage.open(
    app,
    @moonbow_secure_storage.Options::new("test"),
  )
  let results = []
  store.read("", r => {
    results.push(r)
    store.read("\u0000", r => results.push(r))
  })
  store.write("a", "a".repeat(1025), r => results.push(r.map(_ => None)))
  assert_true(results.is_empty())
  app.wait_background()
  assert_true(results is [Err(InvalidKey), Err(ValueTooLarge), Err(InvalidKey)])
}
