const dgram = require('dgram');
const fs = require('fs');
const path = require('path');

class UDPImageReceiver {
    constructor(port = 9000) {
        this.server = dgram.createSocket('udp4');
        this.port = port;
        
        // 存储正在接收的图片信息
        this.currentImage = {
            buffer: null,
            contentType: '',
            filename: 'capture.jpg',
            contentLength: 0,
            receivedBytes: 0,
            headerParsed: false,
            headerBuffer: Buffer.alloc(0)
        };

        // 用于存储多个并发的图片接收
        this.imageQueue = [];
    }

    detectHeader(data) {
        const dataStr = data.toString('utf-8');
        return dataStr.includes('Content-Type:') && 
               dataStr.includes('Content-length:') && 
               dataStr.includes('filename=');
    }

    parseHeader(headerData) {
        const headerStr = headerData.toString('utf-8');
        const headers = headerStr.split('\r\n');
        const parsedHeader = {
            contentType: '',
            filename: 'capture.jpg',
            contentLength: 0
        };

        for (const header of headers) {
            if (header.startsWith('Content-Type:')) {
                parsedHeader.contentType = header.split(':')[1].trim();
            }
            if (header.includes('filename=')) {
                const filenameMatch = header.match(/filename=(.+)/);
                if (filenameMatch) {
                    parsedHeader.filename = filenameMatch[1];
                }
            }
            if (header.startsWith('Content-length:')) {
                parsedHeader.contentLength = parseInt(header.split(':')[1].trim(), 10);
            }
        }

        return parsedHeader;
    }

    start() {
        this.server.on('message', (msg, rinfo) => {
            try {
                // 检查是否是头部信息
                if (this.detectHeader(msg)) {
                    // 解析头部信息
                    const headerInfo = this.parseHeader(msg);
                    
                    // 初始化新的图片接收状态
                    const newImage = {
                        buffer: Buffer.alloc(headerInfo.contentLength),
                        contentType: headerInfo.contentType,
                        filename: headerInfo.filename,
                        contentLength: headerInfo.contentLength,
                        receivedBytes: 0,
                        headerParsed: true,
                        headerBuffer: msg
                    };

                    this.imageQueue.push(newImage);
                    console.log(`准备接收新图片: ${newImage.filename}, 大小: ${newImage.contentLength} 字节`);
                    return;
                }

                // 处理图片数据
                if (this.imageQueue.length === 0) {
                    console.log('收到图片数据，但尚未收到头部信息');
                    return;
                }

                // 处理最近的图片接收
                const currentImage = this.imageQueue[this.imageQueue.length - 1];

                // 如果缓冲区未初始化，则跳过
                if (!currentImage.buffer) {
                    console.log('图片缓冲区未正确初始化');
                    return;
                }

                // 复制数据
                const remainingSpace = currentImage.contentLength - currentImage.receivedBytes;
                const copyLength = Math.min(msg.length, remainingSpace);
                
                msg.copy(
                    currentImage.buffer, 
                    currentImage.receivedBytes, 
                    0, 
                    copyLength
                );

                currentImage.receivedBytes += copyLength;

                console.log(`已接收: ${currentImage.receivedBytes}/${currentImage.contentLength} 字节`);

                // 检查是否接收完成
                if (currentImage.receivedBytes >= currentImage.contentLength) {
                    this.saveImage(currentImage);
                    this.imageQueue.pop(); // 移除已完成的图片
                }

            } catch (error) {
                console.error('处理UDP消息时发生错误:', error);
            }
        });

        this.server.on('listening', () => {
            const address = this.server.address();
            console.log(`UDP服务器监听在 ${address.address}:${address.port}`);
        });

        this.server.on('error', (error) => {
            console.error('UDP服务器错误:', error);
        });

        this.server.bind(this.port, '0.0.0.0');
    }

    saveImage(imageData) {
        const savePath = path.join(__dirname, imageData.filename);
        fs.writeFile(savePath, imageData.buffer, (err) => {
            if (err) {
                console.error('保存图片失败:', err);
            } else {
                console.log(`图片 ${imageData.filename} 保存成功`);
            }
        });
    }
}

// 创建并启动UDP服务器
const receiver = new UDPImageReceiver();
receiver.start();