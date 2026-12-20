import CoreImage
import Foundation
let fields=try String(contentsOfFile:".build/homekit.txt",encoding:.utf8).split(separator:" ")
let number=(UInt64(10)<<31) | (UInt64(2)<<27) | UInt64(fields[0])!
let encoded=String(number,radix:36,uppercase:true)
let url="X-HM://"+String(repeating:"0",count:9-encoded.count)+encoded+fields[1].trimmingCharacters(in:.whitespacesAndNewlines)
let qr=CIFilter(name:"CIQRCodeGenerator",parameters:["inputMessage":Data(url.utf8),"inputCorrectionLevel":"M"])!.outputImage!
let area=qr.extent.insetBy(dx:-4,dy:-4)
let im=qr.composited(over:CIImage(color:.white).cropped(to:area)).transformed(by:CGAffineTransform(scaleX:10,y:10))
let ctx=CIContext()
let path=URL(fileURLWithPath:".build/AppleHome.png")
try ctx.writePNGRepresentation(of:im,to:path,format:.RGBA8,colorSpace:CGColorSpaceCreateDeviceRGB())
let det=CIDetector(ofType:CIDetectorTypeQRCode,context:ctx,options:nil)!
let result=det.features(in:CIImage(contentsOf:path)!).first as? CIQRCodeFeature
guard result?.messageString==url else{exit(1)}
print("Private setup card verified")
