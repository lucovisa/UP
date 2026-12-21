package io.github.upproxy

import android.content.Context
import dalvik.system.DexClassLoader
import java.io.File
import java.security.MessageDigest

object CorePluginLoader {
    fun verifySha256(file: File, expectedHex: String): Boolean {
        if (!file.exists() || !file.isFile) return false
        val digest = MessageDigest.getInstance("SHA-256")
        file.inputStream().use { input ->
            val buf = ByteArray(65536)
            while (true) {
                val read = input.read(buf)
                if (read <= 0) break
                digest.update(buf, 0, read)
            }
        }
        val actual = digest.digest().joinToString("") { "%02x".format(it) }
        return actual.equals(expectedHex.trim().lowercase(), ignoreCase = true)
    }

    // Загрузка внешнего плагина ядра без пересборки основного UI приложения
    fun loadPluginClass(context: Context, pluginApkOrDex: File, expectedSha256: String, className: String): Class<*>? {
        if (!verifySha256(pluginApkOrDex, expectedSha256)) return null
        val optDir = File(context.codeCacheDir, "plugin_opt").apply { mkdirs() }
        val loader = DexClassLoader(
            pluginApkOrDex.absolutePath,
            optDir.absolutePath,
            null,
            context.classLoader
        )
        return loader.loadClass(className)
    }
}