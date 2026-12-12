package com.example.entropy.ble

import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import kotlinx.coroutines.channels.BufferOverflow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import java.nio.charset.StandardCharsets
import java.util.UUID
import java.util.concurrent.ConcurrentLinkedQueue

data class DiscoveredBleDevice(
    val name: String,
    val address: String,
    val rssi: Int
) {
    val signalPercent: Int
        get() = ((rssi + 100) * 100 / 60).coerceIn(5, 100)
}

sealed interface BleConnectionEvent {
    data object Disconnected : BleConnectionEvent
    data class Connecting(val address: String) : BleConnectionEvent
    data class Connected(
        val name: String,
        val address: String,
        val serviceUuid: String,
        val rxCharUuid: String,
        val txCharUuid: String,
        val mtu: Int
    ) : BleConnectionEvent

    data class Error(val message: String) : BleConnectionEvent
}

@SuppressLint("MissingPermission")
class EspBleManager(private val context: Context) {

    companion object {
        // Nordic UART Service (NUS) - most common ESP32 BLE UART profile
        val NUS_SERVICE_UUID: UUID = UUID.fromString("6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
        val NUS_RX_WRITE_UUID: UUID = UUID.fromString("6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
        val NUS_TX_NOTIFY_UUID: UUID = UUID.fromString("6E400003-B5A3-F393-E0A9-E50E24DCCA9E")

        // Custom ESP32 Entropy / Example UUIDs
        val ENTROPY_SERVICE_UUID: UUID = UUID.fromString("4FAFC201-1FB5-459E-8FCC-C5C9C331914B")
        val ENTROPY_NOTIFY_UUID: UUID = UUID.fromString("BEB5483E-36E1-4688-B7F5-EA07361B26A8")

        val CCCD_UUID: UUID = UUID.fromString("00002902-0000-1000-8000-00805F9B34FB")
    }

    private val bluetoothManager: BluetoothManager? =
        context.getSystemService(Context.BLUETOOTH_SERVICE) as? BluetoothManager
    private val bluetoothAdapter: BluetoothAdapter?
        get() = bluetoothManager?.adapter

    private val mainHandler = Handler(Looper.getMainLooper())

    private val _isScanning = MutableStateFlow(false)
    val isScanning: StateFlow<Boolean> = _isScanning.asStateFlow()

    private val _discoveredDevices = MutableStateFlow<List<DiscoveredBleDevice>>(emptyList())
    val discoveredDevices: StateFlow<List<DiscoveredBleDevice>> = _discoveredDevices.asStateFlow()

    private val _connectionEvent = MutableStateFlow<BleConnectionEvent>(BleConnectionEvent.Disconnected)
    val connectionEvent: StateFlow<BleConnectionEvent> = _connectionEvent.asStateFlow()

    private val _incomingChunks = MutableSharedFlow<String>(
        extraBufferCapacity = 512,
        onBufferOverflow = BufferOverflow.DROP_OLDEST
    )
    val incomingChunks: SharedFlow<String> = _incomingChunks.asSharedFlow()

    private val _txEvents = MutableSharedFlow<String>(
        extraBufferCapacity = 128,
        onBufferOverflow = BufferOverflow.DROP_OLDEST
    )
    val txEvents: SharedFlow<String> = _txEvents.asSharedFlow()

    private var activeGatt: BluetoothGatt? = null
    private var notifyCharacteristic: BluetoothGattCharacteristic? = null
    private var writeCharacteristic: BluetoothGattCharacteristic? = null
    private var negotiatedMtu: Int = 23

    private var preferredServiceUuid: UUID? = null
    private var preferredNotifyUuid: UUID? = null
    private var preferredWriteUuid: UUID? = null

    private val writeQueue = ConcurrentLinkedQueue<ByteArray>()
    private var isWriteInProgress = false

    private val writeTimeoutRunnable = Runnable {
        if (isWriteInProgress) {
            isWriteInProgress = false
            _connectionEvent.value = BleConnectionEvent.Error("BLE TX write timeout")
            val gatt = activeGatt
            val charToWrite = writeCharacteristic
            if (gatt != null && charToWrite != null) {
                drainWriteQueue(gatt, charToWrite)
            }
        }
    }

    private val deviceMap = LinkedHashMap<String, DiscoveredBleDevice>()

    private val scanTimeoutRunnable = Runnable { stopScan() }

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            handleScanResult(result)
        }

        override fun onBatchScanResults(results: MutableList<ScanResult>) {
            results.forEach(::handleScanResult)
        }

        override fun onScanFailed(errorCode: Int) {
            _isScanning.value = false
            _connectionEvent.value = BleConnectionEvent.Error("BLE scan failed (code $errorCode)")
        }
    }

    private fun handleScanResult(result: ScanResult) {
        val device = result.device ?: return
        val address = device.address ?: return
        val name = try {
            device.name ?: result.scanRecord?.deviceName ?: "ESP32-UNKNOWN"
        } catch (_: SecurityException) {
            "ESP32-BLE"
        }

        deviceMap[address] = DiscoveredBleDevice(
            name = name,
            address = address,
            rssi = result.rssi
        )
        _discoveredDevices.value = deviceMap.values
            .sortedWith(
                compareByDescending<DiscoveredBleDevice> {
                    it.name.equals("BLACKBOX_ESP32", ignoreCase = true)
                }.thenByDescending {
                    it.name.contains("BLACKBOX", ignoreCase = true) ||
                        it.name.contains("ENTROPY", ignoreCase = true) ||
                        it.name.contains("ESP32", ignoreCase = true)
                }.thenByDescending { it.rssi }
            )
            .toList()
    }

    fun isBluetoothAvailableAndEnabled(): Boolean {
        return bluetoothAdapter?.isEnabled == true
    }

    fun startScan(timeoutMs: Long = 10_000L): Result<Unit> {
        val adapter = bluetoothAdapter
            ?: return Result.failure(IllegalStateException("Bluetooth adapter unavailable on this device"))
        if (!adapter.isEnabled) {
            return Result.failure(IllegalStateException("Bluetooth is turned OFF"))
        }
        if (!BlePermissions.hasScanPermission(context)) {
            return Result.failure(SecurityException("Missing Bluetooth scan permission"))
        }

        val scanner = adapter.bluetoothLeScanner
            ?: return Result.failure(IllegalStateException("BLE scanner unavailable"))

        stopScan()
        deviceMap.clear()
        _discoveredDevices.value = emptyList()

        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()

        return try {
            scanner.startScan(null, settings, scanCallback)
            _isScanning.value = true
            mainHandler.removeCallbacks(scanTimeoutRunnable)
            mainHandler.postDelayed(scanTimeoutRunnable, timeoutMs)
            Result.success(Unit)
        } catch (se: SecurityException) {
            _isScanning.value = false
            Result.failure(se)
        } catch (t: Throwable) {
            _isScanning.value = false
            Result.failure(t)
        }
    }

    fun stopScan() {
        mainHandler.removeCallbacks(scanTimeoutRunnable)
        if (!_isScanning.value) return
        val scanner = bluetoothAdapter?.bluetoothLeScanner
        try {
            if (BlePermissions.hasScanPermission(context)) {
                scanner?.stopScan(scanCallback)
            }
        } catch (_: Throwable) {
        } finally {
            _isScanning.value = false
        }
    }

    fun connect(
        macAddress: String,
        serviceUuid: String? = null,
        notifyUuid: String? = null,
        writeUuid: String? = null
    ): Result<Unit> {
        val adapter = bluetoothAdapter
            ?: return Result.failure(IllegalStateException("Bluetooth adapter unavailable"))
        if (!adapter.isEnabled) {
            return Result.failure(IllegalStateException("Bluetooth is turned OFF"))
        }
        if (!BlePermissions.hasConnectPermission(context)) {
            return Result.failure(SecurityException("Missing BLUETOOTH_CONNECT permission"))
        }

        stopScan()
        disconnectInternal(notifyEvent = false)

        preferredServiceUuid = serviceUuid?.let { runCatching { UUID.fromString(it) }.getOrNull() }
        preferredNotifyUuid = notifyUuid?.let { runCatching { UUID.fromString(it) }.getOrNull() }
        preferredWriteUuid = writeUuid?.let { runCatching { UUID.fromString(it) }.getOrNull() }

        val device: BluetoothDevice = try {
            adapter.getRemoteDevice(macAddress)
        } catch (e: IllegalArgumentException) {
            return Result.failure(e)
        }

        _connectionEvent.value = BleConnectionEvent.Connecting(macAddress)
        return try {
            activeGatt = device.connectGatt(context, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
            Result.success(Unit)
        } catch (se: SecurityException) {
            _connectionEvent.value = BleConnectionEvent.Error("Permission denied connecting to $macAddress")
            Result.failure(se)
        }
    }

    fun disconnect() {
        disconnectInternal(notifyEvent = true)
    }

    private fun disconnectInternal(notifyEvent: Boolean) {
        mainHandler.removeCallbacks(writeTimeoutRunnable)
        writeQueue.clear()
        isWriteInProgress = false
        notifyCharacteristic = null
        writeCharacteristic = null
        negotiatedMtu = 23

        val gatt = activeGatt
        activeGatt = null
        if (gatt != null) {
            try {
                gatt.disconnect()
                gatt.close()
            } catch (_: Throwable) {
            }
        }
        if (notifyEvent) {
            _connectionEvent.value = BleConnectionEvent.Disconnected
        }
    }

    fun sendString(text: String, appendNewline: Boolean = true): Result<Unit> {
        val gatt = activeGatt
            ?: return Result.failure(IllegalStateException("Not connected to any ESP32 device"))
        val charToWrite = writeCharacteristic
            ?: return Result.failure(IllegalStateException("ESP32 writable TX characteristic not found"))
        if (!BlePermissions.hasConnectPermission(context)) {
            return Result.failure(SecurityException("Missing BLUETOOTH_CONNECT permission"))
        }

        val payloadString = if (appendNewline && !text.endsWith("\n")) "$text\n" else text
        val bytes = payloadString.toByteArray(StandardCharsets.UTF_8)
        val chunkLimit = (negotiatedMtu - 3).coerceIn(20, 512)

        var offset = 0
        while (offset < bytes.size) {
            val end = (offset + chunkLimit).coerceAtMost(bytes.size)
            writeQueue.add(bytes.copyOfRange(offset, end))
            offset = end
        }

        _txEvents.tryEmit(text.trimEnd('\r', '\n'))
        drainWriteQueue(gatt, charToWrite)
        return Result.success(Unit)
    }

    @Synchronized
    private fun drainWriteQueue(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
        if (isWriteInProgress) return
        val nextChunk = writeQueue.poll() ?: return
        isWriteInProgress = true

        val writeType = if ((characteristic.properties and BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0 &&
            (characteristic.properties and BluetoothGattCharacteristic.PROPERTY_WRITE) == 0
        ) {
            BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        } else {
            BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
        }

        val initiated = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            gatt.writeCharacteristic(characteristic, nextChunk, writeType) == android.bluetooth.BluetoothStatusCodes.SUCCESS
        } else {
            @Suppress("DEPRECATION")
            characteristic.writeType = writeType
            @Suppress("DEPRECATION")
            characteristic.value = nextChunk
            @Suppress("DEPRECATION")
            gatt.writeCharacteristic(characteristic)
        }

        if (!initiated) {
            isWriteInProgress = false
            _connectionEvent.value = BleConnectionEvent.Error("Failed to write BLE characteristic")
        } else {
            mainHandler.removeCallbacks(writeTimeoutRunnable)
            mainHandler.postDelayed(writeTimeoutRunnable, 2000L)
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(gatt: BluetoothGatt, status: Int, newState: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS && newState == BluetoothProfile.STATE_DISCONNECTED) {
                _connectionEvent.value = BleConnectionEvent.Error("BLE link dropped (status $status)")
                disconnectInternal(notifyEvent = true)
                return
            }

            when (newState) {
                BluetoothProfile.STATE_CONNECTED -> {
                    val mtuRequested = runCatching { gatt.requestMtu(247) }.getOrDefault(false)
                    if (!mtuRequested) {
                        gatt.discoverServices()
                    }
                }
                BluetoothProfile.STATE_DISCONNECTED -> {
                    disconnectInternal(notifyEvent = true)
                }
            }
        }

        override fun onMtuChanged(gatt: BluetoothGatt, mtu: Int, status: Int) {
            if (status == BluetoothGatt.GATT_SUCCESS) {
                negotiatedMtu = mtu
            }
            gatt.discoverServices()
        }

        override fun onServicesDiscovered(gatt: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                _connectionEvent.value = BleConnectionEvent.Error("Service discovery failed ($status)")
                return
            }

            val resolved = resolveCharacteristics(gatt)
            notifyCharacteristic = resolved.first
            writeCharacteristic = resolved.second

            val notifyChar = notifyCharacteristic
            val writeChar = writeCharacteristic

            if (notifyChar != null) {
                gatt.setCharacteristicNotification(notifyChar, true)
                val cccd = notifyChar.getDescriptor(CCCD_UUID)
                if (cccd != null) {
                    val enableVal = if ((notifyChar.properties and BluetoothGattCharacteristic.PROPERTY_NOTIFY) != 0) {
                        BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                    } else {
                        BluetoothGattDescriptor.ENABLE_INDICATION_VALUE
                    }
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                        gatt.writeDescriptor(cccd, enableVal)
                    } else {
                        @Suppress("DEPRECATION")
                        cccd.value = enableVal
                        @Suppress("DEPRECATION")
                        gatt.writeDescriptor(cccd)
                    }
                }
            }

            val deviceName = runCatching { gatt.device.name }.getOrNull() ?: "ESP32-NODE"
            _connectionEvent.value = BleConnectionEvent.Connected(
                name = deviceName,
                address = gatt.device.address ?: "UNKNOWN",
                serviceUuid = notifyChar?.service?.uuid?.toString()
                    ?: writeChar?.service?.uuid?.toString()
                    ?: "AUTO",
                rxCharUuid = notifyChar?.uuid?.toString() ?: "NONE",
                txCharUuid = writeChar?.uuid?.toString() ?: "NONE",
                mtu = negotiatedMtu
            )
        }

        // Android 13+ (API 33+)
        override fun onCharacteristicChanged(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray
        ) {
            val text = String(value, StandardCharsets.UTF_8)
            _incomingChunks.tryEmit(text)
        }

        // Legacy Android 12 and below
        @Deprecated("Deprecated in Java")
        override fun onCharacteristicChanged(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic
        ) {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
                @Suppress("DEPRECATION")
                val bytes = characteristic.value ?: return
                _incomingChunks.tryEmit(String(bytes, StandardCharsets.UTF_8))
            }
        }

        override fun onCharacteristicWrite(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            status: Int
        ) {
            mainHandler.removeCallbacks(writeTimeoutRunnable)
            isWriteInProgress = false
            if (status == BluetoothGatt.GATT_SUCCESS) {
                writeCharacteristic?.let { drainWriteQueue(gatt, it) }
            } else {
                writeQueue.clear()
                _connectionEvent.value = BleConnectionEvent.Error("BLE TX write failed (status $status)")
            }
        }
    }

    private fun resolveCharacteristics(
        gatt: BluetoothGatt
    ): Pair<BluetoothGattCharacteristic?, BluetoothGattCharacteristic?> {
        val services = gatt.services.orEmpty()
        val allChars = services.flatMap { it.characteristics.orEmpty() }

        fun findByUuid(uuid: UUID?): BluetoothGattCharacteristic? =
            if (uuid == null) null else allChars.firstOrNull { it.uuid == uuid }

        val notifyChar = findByUuid(preferredNotifyUuid)
            ?: findByUuid(NUS_TX_NOTIFY_UUID)
            ?: findByUuid(ENTROPY_NOTIFY_UUID)
            ?: services.firstOrNull { it.uuid == preferredServiceUuid || it.uuid == NUS_SERVICE_UUID || it.uuid == ENTROPY_SERVICE_UUID }
                ?.characteristics
                ?.firstOrNull { it.hasNotifyOrIndicate() }
            ?: allChars.firstOrNull { it.hasNotifyOrIndicate() }

        val writeChar = findByUuid(preferredWriteUuid)
            ?: findByUuid(NUS_RX_WRITE_UUID)
            ?: services.firstOrNull { it.uuid == preferredServiceUuid || it.uuid == NUS_SERVICE_UUID || it.uuid == ENTROPY_SERVICE_UUID }
                ?.characteristics
                ?.firstOrNull { it.hasWrite() }
            ?: allChars.firstOrNull { it.hasWrite() }

        return notifyChar to writeChar
    }

    private fun BluetoothGattCharacteristic.hasNotifyOrIndicate(): Boolean =
        (properties and (BluetoothGattCharacteristic.PROPERTY_NOTIFY or BluetoothGattCharacteristic.PROPERTY_INDICATE)) != 0

    private fun BluetoothGattCharacteristic.hasWrite(): Boolean =
        (properties and (BluetoothGattCharacteristic.PROPERTY_WRITE or BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE)) != 0
}
