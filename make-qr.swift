import Foundation
import CoreImage
let filter=CIFilter(name:"CIQRCodeGenerator")!
filter.setValue(Data("https://oscillune.github.io/".utf8),forKey:"inputMessage")
filter.setValue("M",forKey:"inputCorrectionLevel")
let img=filter.outputImage!
let n=Int(img.extent.width)
var rgba=[UInt8](repeating:0,count:n*n*4)
let ctx=CIContext()
ctx.render(img,toBitmap:&rgba,rowBytes:n*4,bounds:img.extent,format:.RGBA8,colorSpace:CGColorSpaceCreateDeviceRGB())
print("/* QR code: https://oscillune.github.io/ ; generated locally using CoreImage. */")
print("enum { ATB_QR_SIZE = \(n) };")
print("static const unsigned char atb_qr[ATB_QR_SIZE][ATB_QR_SIZE] = {")
for y in 0..<n {
  let bits=(0..<n).map { x in rgba[((n-1-y)*n+x)*4]<128 ? "1":"0" }
  print(" {"+bits.joined(separator:",")+"},")
}
print("};")
