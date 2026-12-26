import Foundation
import Vision
let url=URL(fileURLWithPath:"qa/about.png")
let req=VNDetectBarcodesRequest()
req.symbologies=[.qr]
let handler=VNImageRequestHandler(url:url)
try handler.perform([req])
let vals=req.results?.compactMap{$0.payloadStringValue} ?? []
precondition(vals == ["https://oscillune.github.io/"], "Unexpected QR: \(vals)")
print("Rendered on-device About QR decoded by Apple Vision: \(vals[0]) PASS")
