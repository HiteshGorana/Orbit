import CryptoKit
import Foundation
import Darwin

@main
struct HistoryTests {
    static func main() throws {
        let args = CommandLine.arguments
        if args.count == 4 {
            let db = try History(path: args[2], secret: SymmetricKey(data: Data(contentsOf: URL(fileURLWithPath: args[3]))))
            let count = Int(args[1])!
            var ids: [Int64] = []
            for i in 1...count {
                try autoreleasepool {
                    let blob: NSArray = i % 10 == 0 ? [Data(repeating: 17, count: 1024 * 1024)] : []
                    let row: NSArray = [0, "private sample \(i)", "Fixture", [["public.utf8-plain-text", Data("sample".utf8)] as [Any]]]
                    try db.save(Int64(i), Int64(i), i == 1, row, blob, ids)
                    ids.append(Int64(i))
                }
            }
            // Leave a hot journal after dirty pages have been written out.
            try db.exec("PRAGMA cache_size=5; BEGIN IMMEDIATE; DELETE FROM history")
            _exit(17)
        }
        let count = args.contains("--measure") ? 1000 : 10
        let folder = URL(fileURLWithPath: "build").appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let path = folder.appendingPathComponent("test.db").path
        let secret = SymmetricKey(size: .bits256)
        let keyURL = folder.appendingPathComponent("key")
        try secret.withUnsafeBytes { try Data($0).write(to: keyURL) }
        let child = Process()
        child.executableURL = URL(fileURLWithPath: args[0])
        child.arguments = [String(count), path, keyURL.path]
        try child.run()
        child.waitUntilExit()
        precondition(child.terminationStatus == 17)
        let start = DispatchTime.now().uptimeNanoseconds
        let db = try History(path: path, secret: secret)
        let recovered = try db.load(0)
        let elapsed = DispatchTime.now().uptimeNanoseconds - start
        precondition(recovered.count == count)
        precondition((recovered[0] as! NSArray)[0] as! Int == count)
        precondition((recovered[count-1] as! NSArray)[2] as! Int == 1)
        var usage = rusage()
        getrusage(RUSAGE_SELF, &usage)
        let next = DispatchTime.now().uptimeNanoseconds
        let normal = try History(path: path, secret: secret).load(0)
        precondition(normal.count == count)
        let startup = DispatchTime.now().uptimeNanoseconds - next
        print("\(count) rows, clean open \(Double(startup)/1e6) ms, crash recovery \(Double(elapsed)/1e6) ms, recovery peak RSS \(usage.ru_maxrss/1048576) MiB")
        let images = try db.images(10)
        precondition((images[0] as! Data).count == 1024 * 1024)
        let file = try Data(contentsOf: URL(fileURLWithPath: path), options: .mappedIfSafe)
        precondition(file.range(of: Data("private sample".utf8)) == nil)
        let wrong = try History(path: path, secret: SymmetricKey(size: .bits256))
        precondition((try? wrong.load(0)) == nil)
        let retained = try db.load(Int64(count-1))
        precondition(retained.count == 1)
        try db.exec("UPDATE history SET images=zeroblob(100)")
        precondition((try? db.images(Int64(count))) == nil)
        try db.save(2000, 2000, false, ["replacement"], [], [])
        let replaced = try db.load(0)
        precondition(replaced.count == 1)
        print("History checks passed")
    }
}
