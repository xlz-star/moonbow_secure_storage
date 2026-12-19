package dev.moonbow.securestorage;

import android.content.Context;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.AtomicFile;
import dev.gpui.GPUIPlugin;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.security.GeneralSecurityException;
import java.security.KeyStore;
import java.security.MessageDigest;
import java.util.Arrays;
import javax.crypto.AEADBadTagException;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

public final class SecureStoragePlugin implements GPUIPlugin {
    private static final String ALIAS = "dev.moonbow.securestorage.v1";
    private static volatile Context context;
    private static final byte MISSING = 1, UNAVAILABLE = 2, DENIED = 3, CORRUPT = 4, IO_ERROR = 5;
    private static final int IV_SIZE = 12, TAG_SIZE = 16;

    @Override public void onAttach(Binding binding) {
        context = binding.applicationContext();
    }

    private static SecretKey key(boolean create) throws GeneralSecurityException, IOException {
        KeyStore store = KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        SecretKey key = (SecretKey) store.getKey(ALIAS, null);
        if (key != null || !create) return key;
        KeyGenerator generator = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore");
        generator.init(new KeyGenParameterSpec.Builder(ALIAS,
                KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
                .setKeySize(256).setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
        return generator.generateKey();
    }

    // JNI 在后台调用。串行化首次生成密钥和 AtomicFile 的读写。首字节是状态码。
    public static synchronized byte[] execute(int op, byte[] name, byte[] value) {
        if (context == null) return new byte[]{UNAVAILABLE};
        try {
            File dir = new File(context.getNoBackupFilesDir(), ALIAS);
            StringBuilder id = new StringBuilder();
            for (byte b : MessageDigest.getInstance("SHA-256").digest(name)) {
                id.append(Character.forDigit((b >>> 4) & 15, 16)).append(Character.forDigit(b & 15, 16));
            }
            AtomicFile file = new AtomicFile(new File(dir, id.toString()));
            if (op == 2) {
                file.delete();
                return new byte[]{file.getBaseFile().exists() ? IO_ERROR : (byte) 0};
            }
            Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
            if (op == 0) {
                byte[] record;
                try {
                    record = file.readFully();
                } catch (FileNotFoundException error) {
                    return new byte[]{file.getBaseFile().exists() ? IO_ERROR : MISSING};
                }
                if (record.length < 1 + IV_SIZE + TAG_SIZE || record.length > 1 + IV_SIZE + TAG_SIZE + 1024 || record[0] != 1)
                    return new byte[]{CORRUPT};
                SecretKey key = key(false);
                if (key == null) return new byte[]{DENIED};
                cipher.init(Cipher.DECRYPT_MODE, key, new GCMParameterSpec(TAG_SIZE * 8, record, 1, IV_SIZE));
                cipher.updateAAD(name);
                byte[] plain = cipher.doFinal(record, 1 + IV_SIZE, record.length - 1 - IV_SIZE);
                byte[] reply = new byte[1 + plain.length];
                System.arraycopy(plain, 0, reply, 1, plain.length);
                Arrays.fill(plain, (byte) 0);
                return reply;
            }
            cipher.init(Cipher.ENCRYPT_MODE, key(true));
            cipher.updateAAD(name);
            byte[] encrypted = cipher.doFinal(value);
            byte[] iv = cipher.getIV();
            if (iv.length != IV_SIZE) return new byte[]{IO_ERROR};
            if (!dir.isDirectory() && !dir.mkdirs()) return new byte[]{IO_ERROR};
            FileOutputStream out = file.startWrite();
            try {
                out.write(1);
                out.write(iv);
                out.write(encrypted);
                file.finishWrite(out);
            } catch (IOException error) {
                file.failWrite(out);
                throw error;
            }
            return new byte[]{0};
        } catch (AEADBadTagException error) {
            return new byte[]{CORRUPT};
        } catch (GeneralSecurityException | SecurityException error) {
            return new byte[]{DENIED};
        } catch (IOException error) {
            return new byte[]{IO_ERROR};
        } finally {
            Arrays.fill(value, (byte) 0);
        }
    }
}
