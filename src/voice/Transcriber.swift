import AVFoundation
import Foundation
import Speech

// C callback delivered with complete UTF-8 transcript when finished.
public typealias VoiceResultCallback = @convention(c) (UInt64, UnsafePointer<CChar>?, Bool) -> Void

@available(macOS 26.0, *)
private func voiceLocale(hindi: Bool, installedOnly: Bool = true) async -> Locale? {
    let current = Locale.current
    let requested = hindi ? Locale(identifier: "hi_IN")
        : current.language.languageCode == "en" ? current : Locale(identifier: "en_IN")
    let supported = await SpeechTranscriber.supportedLocale(equivalentTo: requested)
    let installed = await SpeechTranscriber.installedLocales
    if let supported, installed.contains(supported) { return supported }
    if !hindi, let english = installed.first(where: { $0.language.languageCode == "en" }) {
        return english
    }
    return installedOnly ? nil : supported
}

// Run model setup outside recording. Never buffer microphone audio during a download.
@_cdecl("orbitVoicePrepareModel")
public func orbitVoicePrepareModel(
    _ hindi: Bool, _ install: Bool, _ completion: @escaping @convention(block) (Int32) -> Void
) {
    Task {
        let status: Int32
        if #available(macOS 26.0, *), SpeechTranscriber.isAvailable,
           let locale = await voiceLocale(hindi: hindi, installedOnly: false) {
            let module = SpeechTranscriber(locale: locale, preset: .transcription)
            switch await AssetInventory.status(forModules: [module]) {
            case .installed:
                status = 1
            case .supported, .downloading:
                if install {
                    do {
                        let request = try await AssetInventory.assetInstallationRequest(supporting: [module])
                        try await request?.downloadAndInstall()
                        status = await voiceLocale(hindi: hindi) == nil ? -1 : 1
                    } catch {
                        status = -1
                    }
                } else {
                    status = 0
                }
            default:
                status = -1
            }
        } else {
            status = -1
        }
        DispatchQueue.main.async { completion(status) }
    }
}

@available(macOS 26.0, *)
private final class AnalyzerSession: @unchecked Sendable {
    let gen: UInt64
    let onResult: VoiceResultCallback
    let stateLock = NSLock()
    var continuation: AsyncStream<AnalyzerInput>.Continuation?
    var converter: AVAudioConverter?
    var targetFormat: AVAudioFormat?
    var analyzer: SpeechAnalyzer?
    var initTask: Task<Void, Never>?
    var resultsTask: Task<Void, Never>?
    var pendingBuffers: [AVAudioPCMBuffer] = []
    var ready = false
    var finished = false
    var cancelled = false
    var committed = ""
    var volatile = ""

    init(gen: UInt64, inputFormat: AVAudioFormat, hindi: Bool, onResult: VoiceResultCallback) {
        self.gen = gen
        self.onResult = onResult

        let (stream, cont) = AsyncStream.makeStream(of: AnalyzerInput.self, bufferingPolicy: .unbounded)
        self.continuation = cont

        self.initTask = Task.detached(priority: .userInitiated) { [weak self] in
            guard let self else {
                cont.finish()
                return
            }
            guard let useLocale = await voiceLocale(hindi: hindi) else {
                cont.finish()
                self.cancel()
                self.onResult(gen, nil, false)
                return
            }
            let transcriber = SpeechTranscriber(locale: useLocale, preset: .transcription)
            let analyzer = SpeechAnalyzer(modules: [transcriber])
            let bestFormat = await SpeechAnalyzer.bestAvailableAudioFormat(
                compatibleWith: [transcriber],
                considering: inputFormat
            )

            let startBundle: (AVAudioConverter?, AVAudioFormat?, [AVAudioPCMBuffer], AsyncStream<AnalyzerInput>.Continuation)? =
                self.stateLock.withLock {
                    if self.cancelled {
                        self.pendingBuffers.removeAll()
                        return nil
                    }
                    self.analyzer = analyzer
                    self.targetFormat = bestFormat
                    let conv = bestFormat.flatMap { inputFormat.isEqual($0) ? nil : AVAudioConverter(from: inputFormat, to: $0) }
                    self.converter = conv
                    self.resultsTask = Task.detached(priority: .userInitiated) { [weak self] in
                        guard let self else { return }
                        do {
                            for try await result in transcriber.results {
                                let piece = String(result.text.characters).trimmingCharacters(in: .whitespacesAndNewlines)
                                let keep = self.stateLock.withLock { () -> Bool in
                                    if self.cancelled { return false }
                                    if result.isFinal {
                                        if !piece.isEmpty && !self.committed.hasSuffix(piece) {
                                            if !self.committed.isEmpty {
                                                self.committed.append(" ")
                                            }
                                            self.committed.append(piece)
                                        }
                                        self.volatile = ""
                                    } else if !piece.isEmpty {
                                        self.volatile = piece
                                    }
                                    return true
                                }
                                if !keep { return }
                            }
                        } catch {
                            // Emit whatever finalized/partial speech we already gathered.
                        }
                    }
                    let queued = self.pendingBuffers
                    self.pendingBuffers.removeAll()
                    self.ready = true
                    return (conv, bestFormat, queued, cont)
                }
            guard let (conv, targetFmt, queued, streamCont) = startBundle else {
                cont.finish()
                return
            }

            do {
                if let targetFmt {
                    try await analyzer.prepareToAnalyze(in: targetFmt)
                }
                for raw in queued {
                    self.yieldConverted(raw, converter: conv, target: targetFmt, continuation: streamCont)
                }
                try await analyzer.start(inputSequence: stream)
            } catch {
                streamCont.finish()
            }
        }
    }

    private func yieldConverted(
        _ buffer: AVAudioPCMBuffer,
        converter: AVAudioConverter?,
        target: AVAudioFormat?,
        continuation: AsyncStream<AnalyzerInput>.Continuation
    ) {
        if let converter, let target {
            let ratio = target.sampleRate / max(buffer.format.sampleRate, 1.0)
            let capacity = max(AVAudioFrameCount(Double(buffer.frameLength) * ratio) + 64, 256)
            guard let outBuf = AVAudioPCMBuffer(pcmFormat: target, frameCapacity: capacity) else { return }
            var supplied = false
            var convErr: NSError?
            converter.convert(to: outBuf, error: &convErr) { _, outStatus in
                if supplied {
                    outStatus.pointee = .noDataNow
                    return nil
                }
                supplied = true
                outStatus.pointee = .haveData
                return buffer
            }
            if convErr == nil && outBuf.frameLength > 0 {
                continuation.yield(AnalyzerInput(buffer: outBuf))
            }
        } else {
            continuation.yield(AnalyzerInput(buffer: buffer))
        }
    }

    private static func copyBuffer(_ buffer: AVAudioPCMBuffer) -> AVAudioPCMBuffer? {
        guard let copy = AVAudioPCMBuffer(pcmFormat: buffer.format, frameCapacity: buffer.frameLength) else {
            return nil
        }
        copy.frameLength = buffer.frameLength
        if let src = buffer.floatChannelData, let dst = copy.floatChannelData {
            let channels = Int(buffer.format.channelCount)
            let bytes = Int(buffer.frameLength) * MemoryLayout<Float>.size
            for ch in 0..<channels {
                memcpy(dst[ch], src[ch], bytes)
            }
            return copy
        }
        if let src = buffer.int16ChannelData, let dst = copy.int16ChannelData {
            let channels = Int(buffer.format.channelCount)
            let bytes = Int(buffer.frameLength) * MemoryLayout<Int16>.size
            for ch in 0..<channels {
                memcpy(dst[ch], src[ch], bytes)
            }
            return copy
        }
        return nil
    }

    func append(buffer: AVAudioPCMBuffer) {
        // Copy PCM samples immediately so AVAudioEngine can safely reuse its tap buffer.
        guard let copy = Self.copyBuffer(buffer) else { return }
        stateLock.lock()
        if cancelled || finished {
            stateLock.unlock()
            return
        }
        if !ready {
            pendingBuffers.append(copy)
            stateLock.unlock()
            return
        }
        let cont = continuation
        let conv = converter
        let target = targetFormat
        stateLock.unlock()

        if let cont {
            yieldConverted(copy, converter: conv, target: target, continuation: cont)
        }
    }

    func finish() {
        stateLock.lock()
        if finished || cancelled {
            stateLock.unlock()
            return
        }
        finished = true
        let initTask = self.initTask
        stateLock.unlock()

        Task.detached(priority: .userInitiated) { [self] in
            await initTask?.value

            let (wasCancelled, cont, analyzer, resultsTask) = self.stateLock.withLock {
                let c = self.continuation
                self.continuation = nil
                return (self.cancelled, c, self.analyzer, self.resultsTask)
            }

            cont?.finish()
            if !wasCancelled, let analyzer {
                try? await analyzer.finalizeAndFinishThroughEndOfInput()
            }
            await resultsTask?.value

            let finalText: String? = self.stateLock.withLock {
                if self.cancelled { return nil }
                var text = self.committed
                let tail = self.volatile.trimmingCharacters(in: .whitespacesAndNewlines)
                if !tail.isEmpty && !text.hasSuffix(tail) {
                    if !text.isEmpty { text.append(" ") }
                    text.append(tail)
                }
                return text
            }

            if let finalText {
                finalText.withCString { cstr in
                    self.onResult(self.gen, cstr, true)
                }
            }
        }
    }

    func cancel() {
        stateLock.lock()
        cancelled = true
        pendingBuffers.removeAll()
        let cont = continuation
        continuation = nil
        let analyzer = self.analyzer
        let resultsTask = self.resultsTask
        let initTask = self.initTask
        stateLock.unlock()

        cont?.finish()
        initTask?.cancel()
        resultsTask?.cancel()
        if let analyzer {
            Task.detached(priority: .utility) {
                await analyzer.cancelAndFinishNow()
            }
        }
    }
}

private let sessionLock = NSLock()
private var activeSessionStorage: AnyObject?

@_cdecl("orbitVoiceAnalyzerAvailable")
public func orbitVoiceAnalyzerAvailable() -> Int32 {
    if #available(macOS 26.0, *) {
        return SpeechTranscriber.isAvailable ? 1 : 0
    }
    return 0
}

@_cdecl("orbitVoiceAnalyzerStart")
public func orbitVoiceAnalyzerStart(
    _ gen: UInt64,
    _ formatPtr: UnsafeRawPointer,
    _ hindi: Bool,
    _ onResult: VoiceResultCallback
) -> Bool {
    guard #available(macOS 26.0, *) else { return false }
    let format = Unmanaged<AVAudioFormat>.fromOpaque(formatPtr).takeUnretainedValue()
    let session = AnalyzerSession(gen: gen, inputFormat: format, hindi: hindi, onResult: onResult)
    sessionLock.lock()
    let previous = activeSessionStorage as? AnalyzerSession
    activeSessionStorage = session
    sessionLock.unlock()
    previous?.cancel()
    return true
}

@_cdecl("orbitVoiceAnalyzerAppend")
public func orbitVoiceAnalyzerAppend(_ gen: UInt64, _ bufferPtr: UnsafeRawPointer) {
    guard #available(macOS 26.0, *) else { return }
    sessionLock.lock()
    let session = activeSessionStorage as? AnalyzerSession
    sessionLock.unlock()
    guard let session, session.gen == gen else { return }
    let buffer = Unmanaged<AVAudioPCMBuffer>.fromOpaque(bufferPtr).takeUnretainedValue()
    session.append(buffer: buffer)
}

@_cdecl("orbitVoiceAnalyzerFinish")
public func orbitVoiceAnalyzerFinish(_ gen: UInt64) {
    guard #available(macOS 26.0, *) else { return }
    sessionLock.lock()
    let session = activeSessionStorage as? AnalyzerSession
    if session?.gen == gen {
        activeSessionStorage = nil
    }
    sessionLock.unlock()
    guard let session, session.gen == gen else { return }
    session.finish()
}

@_cdecl("orbitVoiceAnalyzerCancel")
public func orbitVoiceAnalyzerCancel(_ gen: UInt64) {
    guard #available(macOS 26.0, *) else { return }
    sessionLock.lock()
    let session = activeSessionStorage as? AnalyzerSession
    if session?.gen == gen {
        activeSessionStorage = nil
    }
    sessionLock.unlock()
    session?.cancel()
}
