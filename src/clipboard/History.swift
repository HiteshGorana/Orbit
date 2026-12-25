import Foundation
import CryptoKit
import Security
import SQLite3

// All calls run on the manager's serial history queue.
private enum Failure: Error { case database, key, format }

final class History {
    let db: OpaquePointer
    let key: SymmetricKey

    #if HISTORY_FIXTURE
    static let testKey = SymmetricKey(size: .bits256)
    static func secret(_ service: String, create: Bool) throws -> SymmetricKey { testKey }
    static func location() throws -> (URL, String) {
        guard CommandLine.arguments.count == 2 else { throw Failure.format }
        return (URL(fileURLWithPath: CommandLine.arguments[1]).appendingPathComponent("fixture.db"), "")
    }
    #else
    static func secret(_ service: String, create: Bool) throws -> SymmetricKey {
        var query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: "history-v1",
            kSecAttrSynchronizable as String: false
        ]
        var result: CFTypeRef?
        let status = SecItemCopyMatching(query.merging([kSecReturnData as String: true]) { _, v in v }
                                        as CFDictionary, &result)
        if status == errSecSuccess, let data = result as? Data, data.count == 32 {
            return SymmetricKey(data: data)
        }
        guard create, status == errSecItemNotFound else { throw Failure.key }
        let key = SymmetricKey(size: .bits256)
        query[kSecValueData as String] = key.withUnsafeBytes { Data($0) }
        query[kSecAttrAccessible as String] = kSecAttrAccessibleWhenUnlockedThisDeviceOnly
        guard SecItemAdd(query as CFDictionary, nil) == errSecSuccess else { throw Failure.key }
        return key
    }

    static func location() throws -> (URL, String) {
        guard let channel = Bundle.main.bundleIdentifier else { throw Failure.format }
        let base = try FileManager.default.url(for: .applicationSupportDirectory, in: .userDomainMask,
                                              appropriateFor: nil, create: true)
        let dir = base.appendingPathComponent(channel).appendingPathComponent("Clipboard")
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true,
                                               attributes: [.posixPermissions: 0o700])
        return (dir.appendingPathComponent("history.sqlite"), channel + ".clipboard")
    }

    #endif

    init(path: String, secret: SymmetricKey) throws {
        key = secret
        var handle: OpaquePointer?
        guard sqlite3_open(path, &handle) == SQLITE_OK, let connection = handle else {
            sqlite3_close(handle)
            throw Failure.database
        }
        db = connection
        try exec("""
            PRAGMA page_size=4096;
            PRAGMA cache_size=-512;
            PRAGMA max_page_count=262144;
            PRAGMA synchronous=FULL;
            PRAGMA journal_mode=DELETE;
            PRAGMA secure_delete=ON;
            CREATE TABLE IF NOT EXISTS history(
                seq INTEGER PRIMARY KEY, token INTEGER UNIQUE, stamp INTEGER, pinned INTEGER,
                metadata BLOB NOT NULL, images BLOB);
            """)
    }

    deinit { sqlite3_close(db) }

    func exec(_ sql: String) throws {
        guard sqlite3_exec(db, sql, nil, nil, nil) == SQLITE_OK else { throw Failure.database }
    }

    func statement(_ sql: String, _ body: (OpaquePointer) throws -> Void) throws {
        var stmt: OpaquePointer?
        guard sqlite3_prepare_v2(db, sql, -1, &stmt, nil) == SQLITE_OK, let s = stmt else {
            throw Failure.database
        }
        defer { sqlite3_finalize(s) }
        try body(s)
    }

    func seal(_ value: NSArray, _ context: String) throws -> Data {
        let data = try PropertyListSerialization.data(fromPropertyList: value, format: .binary, options: 0)
        guard let bytes = try AES.GCM.seal(data, using: key, authenticating: Data(context.utf8)).combined
        else { throw Failure.format }
        return bytes
    }

    func read(_ s: OpaquePointer, _ column: Int32, _ context: String) throws -> NSArray {
        let count = Int(sqlite3_column_bytes(s, column))
        guard count <= 64 << 20, let bytes = sqlite3_column_blob(s, column) else { throw Failure.format }
        let box = try AES.GCM.SealedBox(combined: Data(bytes: bytes, count: count))
        let data = try AES.GCM.open(box, using: key, authenticating: Data(context.utf8))
        guard let array = try PropertyListSerialization.propertyList(from: data, format: nil) as? NSArray
        else { throw Failure.format }
        return array
    }

    func save(_ token: Int64, _ stamp: Int64, _ pinned: Bool, _ row: NSArray, _ images: NSArray,
              _ keep: [Int64]) throws {
        guard keep.count < 1000 else { throw Failure.format }
        let metadata = try seal(row, "row/\(token)/\(stamp)")
        let payload = images.count > 0 ? try seal(images, "images/\(token)") : nil
        try exec("BEGIN IMMEDIATE")
        do {
            let ids = keep.map(String.init).joined(separator: ",")
            try exec("DELETE FROM history WHERE token NOT IN (\(ids))")
            try statement("INSERT INTO history(token,stamp,pinned,metadata,images) VALUES(\(token),\(stamp),\(pinned ? 1 : 0),?,?)") { s in
                for (i, data) in [metadata, payload].enumerated() {
                    guard let data else { continue }
                    let status = data.withUnsafeBytes {
                        sqlite3_bind_blob(s, Int32(i+1), $0.baseAddress, Int32($0.count),
                                          unsafeBitCast(-1, to: sqlite3_destructor_type.self))
                    }
                    guard status == SQLITE_OK else { throw Failure.database }
                }
                guard sqlite3_step(s) == SQLITE_DONE else { throw Failure.database }
            }
            try exec("COMMIT")
            sqlite3_db_release_memory(db)
        } catch {
            try? exec("ROLLBACK")
            throw error
        }
    }

    func load(_ cutoff: Int64) throws -> NSArray {
        try exec("DELETE FROM history WHERE stamp <= \(cutoff)")
        let rows = NSMutableArray()
        try statement("SELECT token, stamp, pinned, metadata FROM history ORDER BY seq DESC LIMIT 1000") { s in
            while true {
                let status = sqlite3_step(s)
                if status == SQLITE_DONE { break }
                guard status == SQLITE_ROW else { throw Failure.database }
                try autoreleasepool {
                    let token = sqlite3_column_int64(s, 0), stamp = sqlite3_column_int64(s, 1)
                    let row = try read(s, 3, "row/\(token)/\(stamp)")
                    rows.add([token, stamp, sqlite3_column_int(s, 2), row] as [Any])
                }
            }
        }
        sqlite3_db_release_memory(db)
        return rows
    }

    func images(_ token: Int64) throws -> NSArray {
        var result: NSArray?
        try statement("SELECT images FROM history WHERE token=\(token)") { s in
            guard sqlite3_step(s) == SQLITE_ROW else { throw Failure.database }
            result = try read(s, 0, "images/\(token)")
        }
        guard let result else { throw Failure.format }
        return result
    }
}

private var history: History?

@_cdecl("orbitHistoryOpen")
func openHistory(_ cutoff: Int64) -> UnsafeRawPointer? {
    do {
        let (url, service) = try History.location()
        let key = try History.secret(service, create: !FileManager.default.fileExists(atPath: url.path))
        let store = try History(path: url.path, secret: key)
        let rows = try store.load(cutoff)
        history = store
        return UnsafeRawPointer(Unmanaged.passRetained(rows).toOpaque())
    } catch { return nil }
}

@_cdecl("orbitHistoryImages")
func historyImages(_ token: Int64) -> UnsafeRawPointer? {
    guard let images = try? history?.images(token) else { return nil }
    return UnsafeRawPointer(Unmanaged.passRetained(images).toOpaque())
}

@_cdecl("orbitHistorySave")
func saveHistory(_ token: Int64, _ stamp: Int64, _ pinned: Bool, _ row: NSArray, _ images: NSArray,
                 _ keep: NSArray) -> Bool {
    guard let store = history, let ids = keep as? [Int64] else { return false }
    do {
        try store.save(token, stamp, pinned, row, images, ids)
        return true
    } catch { return false }
}

@_cdecl("orbitHistoryEdit")
func editHistory(_ token: Int64, _ pin: Int32) -> Bool {
    do {
        if token == 0 {
            history = nil
            let (url, _) = try History.location()
            for suffix in ["", "-journal", "-wal", "-shm"] {
                let path = url.path + suffix
                if FileManager.default.fileExists(atPath: path) { try FileManager.default.removeItem(atPath: path) }
            }
        } else {
            guard let store = history else { return false }
            let operation = pin < 0 ? "DELETE FROM history" : "UPDATE history SET pinned=\(pin)"
            try store.exec("\(operation) WHERE token=\(token)")
        }
        return true
    } catch { return false }
}
