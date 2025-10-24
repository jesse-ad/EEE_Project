import tkinter as tk
from tkinter import simpledialog, messagebox
import serial
import serial.tools.list_ports
import pyperclip
from functools import partial

# Configuration
SERIAL_PORT = 'COM3'  # Change as needed
BAUD_RATE = 115200
TIMEOUT = 1

# --- Dongle CLASS (No changes needed, included for completeness) ---

class Dongle:
    """Class to manage real serial communication with the STM32 board."""
    def __init__(self, port, baudrate, timeout):
        self.port = port
        self.baudrate = baudrate
        self.timeout = timeout
        self.connection = None
        # Carriage return and newline characters required by the STM32 firmware
        self.EOL = b'\r\n' 
    
    def connect(self):
        """Opens the serial port and sends the CONNECT command."""
        try:
            # 1. Open the physical serial port
            self.connection = serial.Serial(
                self.port, 
                self.baudrate, 
                timeout=self.timeout
            )
            
            # 2. Send the command and read the response
            return self._send_command_and_read_response("CONNECT")
            
        except serial.SerialException as e:
            print(f"Serial Connection Error: Could not open port {self.port}. {e}")
            # Give a more specific error message back to the GUI
            return f"ERROR: Port {self.port} not found or in use."
            
    def disconnect(self):
        """Sends DISCONNECT command and closes the serial port."""
        if self.connection and self.connection.is_open:
            try:
                # 1. Send DISCONNECT message
                self.connection.write(b'DISCONNECT' + self.EOL)
                
                # 2. Read the response (optional, but good practice)
                response = self.connection.readline().strip().decode('utf-8')
                print(f"GUI: DISCONNECT sent. Received: {response}")
                
                # 3. Close the port
                self.connection.close()
                self.connection = None
                return True
            except Exception as e:
                print(f"Error during disconnect: {e}")
                return False
        return False

    def _send_command_and_read_response(self, command):
        """Helper function to send a command and read the board's response."""
        if not self.connection or not self.connection.is_open:
            return "ERROR: NOT CONNECTED"
            
        try:
            # Send command + EOL (e.g., b'CONNECT\r\n')
            self.connection.write(command.encode('utf-8') + self.EOL)
            print(f"GUI: Sent: {command}")
            
            # Read the response (up to the timeout)
            # .strip() removes whitespace/newlines, .decode() converts bytes to string
            response = self.connection.readline().strip().decode('utf-8')
            print(f"GUI: Received: {response}")

            if not response:
                return "TIMEOUT: No response from device."
            
            return response
            
        except serial.SerialException as e:
            print(f"Serial Communication Error: {e}")
            self.connection.close()
            self.connection = None
            return f"ERROR: Serial communication failed. {e}"

    def get_code(self, code_id):
        """Sends 'GET_CODE_X' and returns the response (e.g., 'CODE:...')"""
        command = f"GET_CODE_{code_id}"
        return self._send_command_and_read_response(command)
    
    def store_code(self, code_id, new_code):
        """Sends 'STORE_CODE_X:VALUE' and returns the response ('OK' or 'ERROR')."""
        command = f"STORE_CODE_{code_id}:{new_code}"
        return self._send_command_and_read_response(command)


# --- MODIFIED DongleGUI CLASS ---

class DongleGUI(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Dongle Manager")
        self.geometry("600x300")
        self.resizable(False, False)

        # --- Style & Color Configuration ---
        self.BG_COLOR = "#e0f7fa"  # A light cyan background
        self.BUTTON_FONT = ('Arial', 10, 'bold')
        self.LABEL_FONT = ('Arial', 14)
        self.STATUS_FONT = ('Arial', 9)
        
        # Apply background color to root window
        self.configure(bg=self.BG_COLOR)
        # --- End Style ---

        self.dongle_emulator = Dongle(SERIAL_PORT, BAUD_RATE, TIMEOUT)
        self.is_connected = False
        
        # Main Frame for UI switching
        # Apply background color to frame
        self.frame = tk.Frame(self, bg=self.BG_COLOR)
        self.frame.pack(fill='both', expand=True, padx=10, pady=10)

        # Status Label variable
        self.status_text = tk.StringVar(self)
        # Apply background color to status label
        self.status_label = tk.Label(
            self, 
            textvariable=self.status_text, 
            bd=1, 
            relief=tk.SUNKEN, 
            anchor='w',
            bg="#ffffff", # A white background for the status bar looks clean
            fg="#333333",
            font=self.STATUS_FONT,
            padx=5
        )
        self.status_label.pack(side=tk.BOTTOM, fill='x')

        self.protocol("WM_DELETE_WINDOW", self.on_closing)
        
        self.show_connect_ui()
        
    def clear_frame(self):
        """Removes all widgets from the frame."""
        for widget in self.frame.winfo_children():
            widget.destroy()
            
    def show_connect_ui(self):
        """Initial state: Connect Dongle UI."""
        self.clear_frame()
        self.status_text.set("Ready. Please connect the dongle.")

        connect_label = tk.Label(
            self.frame, 
            text="Connect Dongle", 
            font=self.LABEL_FONT,
            bg=self.BG_COLOR  # Apply background color
        )
        connect_label.pack(pady=40)

        connect_button = tk.Button(
            self.frame, 
            text="Connect", 
            command=self.handle_connect, 
            width=15,
            font=self.BUTTON_FONT,
            bg="#007bff",       # Blue background
            fg="white",         # White text
            activebackground="#0056b3", # Darker blue on click
            activeforeground="white"
        )
        connect_button.pack(pady=10)
        
    def show_main_ui(self):
        """Main interface: Code Retrieval/Storage."""
        self.clear_frame()
        self.status_text.set("Device Connected. Select a code slot to manage.")

        # Code Buttons container
        button_frame = tk.Frame(self.frame, bg=self.BG_COLOR) # Apply background color
        button_frame.pack(pady=40)

        for i in range(1, 4):
            # Use functools.partial to pass the code_id argument
            button = tk.Button(
                button_frame, 
                text=f"Manage Code {i}", 
                command=partial(self.handle_code_operation, i), 
                width=15,
                font=self.BUTTON_FONT,
                bg="#28a745",       # Green background
                fg="white",         # White text
                activebackground="#218838", # Darker green on click
                activeforeground="white"
            )
            button.pack(side=tk.LEFT, padx=10, pady=10)

        # Exit Button
        exit_button = tk.Button(
            self.frame, 
            text="Disconnect and Exit", 
            command=self.handle_exit, 
            width=20,
            font=self.BUTTON_FONT,
            bg="#dc3545",       # Red background
            fg="white",         # White text
            activebackground="#c82333", # Darker red on click
            activeforeground="white"
        )
        exit_button.pack(pady=20)

    def handle_connect(self):
        """Handles the 'Connect' button click."""
        self.status_text.set(f"Attempting to connect on {SERIAL_PORT}...")
        self.update() # Force UI update

        # 1. Send CONNECT message
        response = self.dongle_emulator.connect()
        
        # 2. Check response and proceed
        if response == "OK":
            self.is_connected = True
            self.show_main_ui()
            self.status_text.set("Connection successful. Ready.")
        else:
            # --- MODIFIED ERROR MESSAGE ---
            # Show a popup box for a critical error
            messagebox.showerror(
                "Connection Failed",
                f"Could not connect to the dongle.\n\n"
                f"Details: {response}\n\n"
                f"Please check the device connection and ensure '{SERIAL_PORT}' is the correct port."
            )
            # Revert status
            self.status_text.set("Connect Dongle")
            
    def handle_code_operation(self, code_id):
        """Handles 'Get code X' button clicks (Retrieval/Storage)."""
        self.status_text.set(f"Retrieving Code {code_id}...")
        self.update()
        
        # 1. Request code from STM board
        response = self.dongle_emulator.get_code(code_id)
        
        if response.startswith("CODE:"):
            # A. Code is already stored (Retrieval)
            code_value = response.split(":", 1)[1] # Use split with maxsplit=1
            pyperclip.copy(code_value) # Copy to clipboard
            self.status_text.set(f"Code {code_id} copied to clipboard!")
        
        elif response == "NOT_STORED":
            # B. Code is not stored (Prompt for new code)
            new_code = simpledialog.askstring(
                f"Store New Code {code_id}", # Modified title
                f"No code found in slot {code_id}.\n\nPlease enter the new code value to store:",
                parent=self
            )
            
            if new_code:
                new_code = new_code.strip()
                if not new_code: # Check if empty after stripping
                    self.status_text.set("Code entry cancelled or empty.")
                    return

                # i. Send new value to STM for storage
                self.status_text.set(f"Saving Code {code_id} to device...")
                self.update()
                store_response = self.dongle_emulator.store_code(code_id, new_code)
                
                if store_response == "OK":
                    # ii. Copy to clipboard and display message
                    pyperclip.copy(new_code)
                    self.status_text.set(f"Code {code_id} saved and copied to clipboard.")
                else:
                    # --- MODIFIED ERROR MESSAGE ---
                    # Show popup for storage failure
                    messagebox.showerror(
                        "Storage Failed",
                        f"Failed to save Code {code_id} to the device.\n\n"
                        f"Device responded: {store_response}"
                    )
                    self.status_text.set(f"Error saving Code {code_id}.")
            else:
                self.status_text.set("Code entry cancelled.")
        
        else:
            # --- MODIFIED ERROR MESSAGE ---
            # C. Handle other errors (TIMEOUT, ERROR, etc.)
            messagebox.showerror(
                "Retrieval Error",
                f"An error occurred while trying to get Code {code_id}.\n\n"
                f"Device responded: {response}"
            )
            self.status_text.set(f"Error getting Code {code_id}.")


    def handle_exit(self):
        """Handles the 'Exit' button click (Disconnection)."""
        
        # 1. Send DISCONNECT message to STM board
        self.status_text.set("Disconnecting and clearing clipboard...")
        self.dongle_emulator.disconnect()
        
        # 2. Clear the PC's clipboard
        pyperclip.copy('') 
        print("Clipboard cleared.")
        
        # 3. Close the application
        self.destroy()

    def on_closing(self):
        """Ensures clean disconnection if the window is closed via the 'X' button."""
        if self.is_connected:
            self.handle_exit() # Calls disconnect and then closes
        else:
            self.destroy()

# --- Application Entry Point ---
if __name__ == "__main__":
    app = DongleGUI()
    app.mainloop()