/**
 * ESP32C6 センサーデータ収集 Cloudflare Worker
 *
 * アーキテクチャ:
 * ESP32C6 → HTTP POST → Workers → Queue → PostgreSQL
 */

import { Client } from "pg";

// 環境変数の型定義
interface Env {
	SENSOR_QUEUE: Queue<SensorMessage>;
	HYPERDRIVE: Hyperdrive;
	ENVIRONMENT: string;
}

// センサーデータの型定義
interface SensorData {
	temperature: number;
	humidity: number;
	device_id?: string;
	timestamp?: string;
}

// Queue メッセージの型定義
interface SensorMessage {
	temperature: number;
	humidity: number;
	device_id: string;
	received_at: string;
}

// バリデーション関数
function validateSensorData(data: unknown): data is SensorData {
	if (typeof data !== "object" || data === null) {
		return false;
	}

	const obj = data as Record<string, unknown>;

	if (typeof obj.temperature !== "number" || typeof obj.humidity !== "number") {
		return false;
	}

	// 温度: -40°C ~ 125°C (SHT40の仕様範囲)
	if (obj.temperature < -40 || obj.temperature > 125) {
		return false;
	}

	// 湿度: 0% ~ 100%
	if (obj.humidity < 0 || obj.humidity > 100) {
		return false;
	}

	return true;
}

// JSON レスポンスヘルパー
function jsonResponse(data: object, status: number = 200): Response {
	return new Response(JSON.stringify(data), {
		status,
		headers: { "Content-Type": "application/json" },
	});
}

export default {
	/**
	 * HTTP リクエストハンドラ
	 * ESP32C6 からのセンサーデータを受け取り、Queue に送信
	 */
	async fetch(request: Request, env: Env, ctx: ExecutionContext): Promise<Response> {
		const url = new URL(request.url);

		// ヘルスチェック
		if (url.pathname === "/health") {
			return jsonResponse({ status: "ok", timestamp: new Date().toISOString() });
		}

		// センサーデータ受信エンドポイント
		if (url.pathname === "/api/sensor" && request.method === "POST") {
			try {
				const body = await request.json();

				// バリデーション
				if (!validateSensorData(body)) {
					return jsonResponse(
						{
							error: "Invalid sensor data",
							message: "temperature and humidity are required. temperature: -40~125, humidity: 0~100",
						},
						400
					);
				}

				// Queue に送信するメッセージを作成
				const message: SensorMessage = {
					temperature: body.temperature,
					humidity: body.humidity,
					device_id: body.device_id || "esp32c6-default",
					received_at: new Date().toISOString(),
				};

				// Queue に送信
				await env.SENSOR_QUEUE.send(message);

				return jsonResponse({
					success: true,
					message: "Data queued successfully",
					data: message,
				});
			} catch (error) {
				console.error("Error processing sensor data:", error);
				return jsonResponse(
					{
						error: "Failed to process sensor data",
						message: error instanceof Error ? error.message : "Unknown error",
					},
					500
				);
			}
		}

		// 404 Not Found
		return jsonResponse({ error: "Not Found" }, 404);
	},

	/**
	 * Queue コンシューマ
	 * Queue からメッセージを受け取り、PostgreSQL に保存
	 */
	async queue(batch: MessageBatch<SensorMessage>, env: Env): Promise<void> {
		const client = new Client({ connectionString: env.HYPERDRIVE.connectionString });

		try {
			await client.connect();

			// テーブルが存在しない場合は作成
			await client.query(`
				CREATE TABLE IF NOT EXISTS sensor_readings (
					id SERIAL PRIMARY KEY,
					device_id VARCHAR(255) NOT NULL,
					temperature DECIMAL(5, 2) NOT NULL,
					humidity DECIMAL(5, 2) NOT NULL,
					received_at TIMESTAMP WITH TIME ZONE NOT NULL,
					created_at TIMESTAMP WITH TIME ZONE DEFAULT CURRENT_TIMESTAMP
				)
			`);

			// インデックスが存在しない場合は作成
			await client.query(`
				CREATE INDEX IF NOT EXISTS idx_sensor_readings_device_id ON sensor_readings(device_id)
			`);
			await client.query(`
				CREATE INDEX IF NOT EXISTS idx_sensor_readings_received_at ON sensor_readings(received_at)
			`);

			// バッチ処理でメッセージを挿入
			for (const message of batch.messages) {
				const data = message.body;

				try {
					await client.query(
						`INSERT INTO sensor_readings (device_id, temperature, humidity, received_at)
						 VALUES ($1, $2, $3, $4)`,
						[data.device_id, data.temperature, data.humidity, data.received_at]
					);

					// 処理成功を通知
					message.ack();
					console.log(`Saved sensor data: device=${data.device_id}, temp=${data.temperature}, humidity=${data.humidity}`);
				} catch (insertError) {
					console.error(`Failed to insert sensor data:`, insertError);
					// リトライのため ack しない
					message.retry();
				}
			}
		} catch (error) {
			console.error("Database connection error:", error);
			// 全メッセージをリトライ
			for (const message of batch.messages) {
				message.retry();
			}
		} finally {
			await client.end();
		}
	},
} satisfies ExportedHandler<Env, SensorMessage>;
