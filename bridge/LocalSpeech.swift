import Foundation
import AVFoundation
import Speech

@main struct LocalSpeech {
    static func main() async throws {
        guard let locale = await SpeechTranscriber.installedLocales.first(where: { $0.identifier == "zh_CN" }) else { exit(2) }
        let module = SpeechTranscriber(locale:locale, preset:.transcription)
        let engine = SpeechAnalyzer(modules:[module])
        let data=FileHandle.standardInput.readDataToEndOfFile()
        guard data.count >= 8000 && data.count <= 662400 else {exit(3)}
        let fmt = AVAudioFormat(commonFormat:.pcmFormatInt16,sampleRate:16000,channels:1,interleaved:false)!
        let n=AVAudioFrameCount(data.count/2)
        let buf=AVAudioPCMBuffer(pcmFormat:fmt,frameCapacity:n)!
        buf.frameLength=n
        data.copyBytes(to: UnsafeMutableRawBufferPointer(start:buf.int16ChannelData![0],count:Int(n)*2))
        let input=AsyncStream<AnalyzerInput>.makeStream()
        let result=Task {
            var text=""
            for try await part in module.results where part.isFinal {text += String(part.text.characters)}
            return text
        }
        input.continuation.yield(AnalyzerInput(buffer:buf))
        input.continuation.finish()
        if let last=try await engine.analyzeSequence(input.stream) {
            try await engine.finalizeAndFinish(through:last)
        } else {exit(4)}
        print(try await result.value)
    }
}
